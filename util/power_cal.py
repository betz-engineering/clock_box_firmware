#!/usr/bin/env python3
"""
Approximate output power calibration for the clock_box.

Step 1, measure (needs the clock_box on USB and a Tektronix MDO4000 on the network):

    ./power_cal.py measure --scope 192.168.1.10

    Sweeps all PWR codes at a set of frequencies, measures the fundamental with the
    MDO RF input (peak marker) and appends the raw readings to power_cal.csv.
    Already measured points are skipped, so an interrupted run can be resumed.

Step 2, fit (no hardware needed):

    ./power_cal.py fit --cable-loss 1000:0.8,6000:2.1  # MHz:dB, e.g. from a network analyzer
    ./power_cal.py fit --cable-loss 1.5                # constant loss

    Picks the PWR codes the firmware needs, checks the interpolation error
    (including on validation frequencies which are not part of the table) and
    writes ../src/power_cal_table.h.
"""
import argparse
import csv
import glob
import math
import os
import socket
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CSV = os.path.join(HERE, "power_cal.csv")
DEFAULT_HEADER = os.path.join(HERE, "..", "src", "power_cal_table.h")

MHZ = 1000000

# Frequencies which end up in the firmware table [Hz].
# Log-spaced at the low end, ~400 MHz steps above 1 GHz.
# Both sides of 3.2 GHz, where RFoutA switches from channel divider to direct VCO.
GRID_FREQS = [
    int(f * MHZ)
    for f in (12.5, 25, 50, 100, 200, 300, 400, 600, 800, 1000, 1200, 1600, 2000,
              2400, 2800, 3199, 3200, 3600, 4000, 4400, 4800, 5200, 5600, 6000)
]

# Frequencies in between, only used to check the interpolation error [Hz]
VALIDATION_FREQS = [
    int(f * MHZ)
    for f in (17, 70, 150, 250, 500, 700, 900, 1400, 2200, 3000, 3400, 4200, 5000, 5800)
]

CODES = list(range(64))
F_MAX_SCOPE = 6000 * MHZ  # MDO4000 with SA6 option


# --------------------------------------------------------------------------
#  Instruments
# --------------------------------------------------------------------------
class ClockBox:
    """clock_box USB serial interface"""

    def __init__(self, port=None):
        import serial  # pyserial

        if port is None:
            ports = glob.glob("/dev/serial/by-id/*clock_box*")
            if not ports:
                sys.exit("clock_box not found. Use --port")
            port = ports[0]
        self.ser = serial.Serial(port, timeout=1)
        time.sleep(0.2)
        self.ser.reset_input_buffer()

    def cmd(self, s):
        self.ser.write((s + "\n").encode())
        return self.ser.readline().decode().strip()

    def set_freq(self, f_hz):
        if self.cmd(f"f {f_hz}") != "OK":
            raise RuntimeError(f"clock_box rejected f {f_hz}")

    def set_pwr(self, code):
        if self.cmd(f"p {code}") != "OK":
            raise RuntimeError(f"clock_box rejected p {code}")

    def get_freq(self):
        return int(self.cmd("f?").split()[2])

    def get_pwr(self):
        return int(self.cmd("p?").split()[2])


class MDO4000:
    """Tektronix MDO4000 RF input, SCPI over the raw TCP socket server"""

    def __init__(self, addr, timeout=10):
        host, _, port = addr.partition(":")
        self.sock = socket.create_connection((host, int(port or 4000)), timeout=timeout)
        self.buf = b""

    def write(self, s):
        self.sock.sendall((s + "\n").encode())

    def query(self, s):
        self.write(s)
        while b"\n" not in self.buf:
            chunk = self.sock.recv(4096)
            if not chunk:
                raise ConnectionError("scope closed the connection")
            self.buf += chunk
        line, _, self.buf = self.buf.partition(b"\n")
        return line.decode().strip()

    def setup(self, span=10e6, ref_level=10):
        print("scope:", self.query("*IDN?"))
        self.write("RF:UNIts DBM")
        self.write(f"RF:SPAN {span:g}")
        self.write("RF:RBW:MODe AUTO")
        self.write(f"RF:REFLevel {ref_level:g}")
        self.write("SELect:RF_NORMal ON")
        self.write("TRIGger:A:MODe AUTO")
        self.write("ACQuire:STOPAfter SEQuence")
        # Reference marker on the highest peak
        self.write("MARKER:PEAK:STATE ON")
        self.write("MARKER:PEAK:MAXimum 1")
        self.write("MARKER:PEAK:THReshold -60")
        self.query("*OPC?")

    def set_center(self, f_hz):
        self.write(f"RF:FREQuency {f_hz:g}")
        self.query("*OPC?")

    def measure_peak(self):
        """Take a single acquisition, return (amplitude [dBm], frequency [Hz]) of the peak"""
        self.write("ACQuire:STATE ON")
        self.query("*OPC?")  # returns once the single acquisition has finished
        time.sleep(0.3)
        amp = float(self.query("MARKER:REFERence:AMPlitude?").split()[-1])
        freq = float(self.query("MARKER:REFERence:FREQuency?").split()[-1])
        return amp, freq


# --------------------------------------------------------------------------
#  Measure
# --------------------------------------------------------------------------
CSV_FIELDS = ["f_hz", "code", "dbm_raw", "f_marker_hz", "validation"]


def load_csv(fname):
    rows = []
    if os.path.exists(fname):
        with open(fname) as f:
            for r in csv.DictReader(f):
                rows.append({
                    "f_hz": int(r["f_hz"]),
                    "code": int(r["code"]),
                    "dbm_raw": float(r["dbm_raw"]),
                    "f_marker_hz": float(r["f_marker_hz"]),
                    "validation": int(r["validation"]),
                })
    return rows


def cmd_measure(args):
    done = {(r["f_hz"], r["code"]) for r in load_csv(args.csv)}
    new_file = not os.path.exists(args.csv)

    freqs = [(f, 0) for f in GRID_FREQS]
    if not args.no_validation:
        freqs += [(f, 1) for f in VALIDATION_FREQS]
    freqs = [(f, v) for f, v in freqs if f <= F_MAX_SCOPE]

    todo = sum(1 for f, _ in freqs for c in CODES if (f, c) not in done)
    print(f"{todo} points to measure, {len(done)} already in {args.csv}")
    if todo == 0:
        return

    box = ClockBox(args.port)
    f_orig, p_orig = box.get_freq(), box.get_pwr()
    scope = MDO4000(args.scope)
    scope.setup(span=args.span)

    t_start = time.time()
    n = 0
    with open(args.csv, "a", newline="") as fcsv:
        w = csv.DictWriter(fcsv, CSV_FIELDS)
        if new_file:
            w.writeheader()
        try:
            for f_hz, is_val in freqs:
                codes = [c for c in CODES if (f_hz, c) not in done]
                if not codes:
                    continue
                box.set_freq(f_hz)
                scope.set_center(f_hz)
                for code in codes:
                    box.set_pwr(code)
                    time.sleep(args.settle)
                    amp, f_mark = scope.measure_peak()
                    n += 1
                    warn = ""
                    if abs(f_mark - f_hz) > args.span / 10:
                        warn = "  !!! marker not on the carrier, discarded"
                    else:
                        w.writerow({
                            "f_hz": f_hz, "code": code, "dbm_raw": f"{amp:.2f}",
                            "f_marker_hz": f"{f_mark:.0f}", "validation": is_val,
                        })
                        fcsv.flush()
                    eta = (time.time() - t_start) / n * (todo - n)
                    print(f"{f_hz / MHZ:8.1f} MHz  PWR {code:2d}: {amp:7.2f} dBm"
                          f"  [{n}/{todo}, {eta / 60:.0f} min left]{warn}")
        finally:
            box.set_freq(f_orig)
            box.set_pwr(p_orig)


# --------------------------------------------------------------------------
#  Fit. The interpolation below mirrors power_cal_dbm() in the firmware exactly.
# --------------------------------------------------------------------------
def c_div(a, b):
    """C-style integer division, truncating towards zero"""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q


def axis_frac(axis, x):
    """index i and 8 bit fraction t (0..256) of x between axis[i] and axis[i + 1]"""
    if x <= axis[0]:
        return 0, 0
    if x >= axis[-1]:
        return len(axis) - 2, 256
    i = 0
    while x >= axis[i + 1]:
        i += 1
    return i, (x - axis[i]) * 256 // (axis[i + 1] - axis[i])


def interp_x2(f_khz, codes, tab, f_hz, code):
    """Bilinear interpolation, returns 0.5 dB units * 65536"""
    i, tf = axis_frac(f_khz, f_hz // 1000)
    j, tc = axis_frac(codes, code)
    v0 = tab[i][j] * (256 - tc) + tab[i][j + 1] * tc
    v1 = tab[i + 1][j] * (256 - tc) + tab[i + 1][j + 1] * tc
    return v0 * (256 - tf) + v1 * tf


def interp_dbm(f_khz, codes, tab, f_hz, code):
    """Integer dBm, as shown on the OLED"""
    v = interp_x2(f_khz, codes, tab, f_hz, code)
    return c_div(v + (65536 if v >= 0 else -65536), 131072)


def load_cable_loss(arg):
    """
    Returns a function f_hz -> cable loss [dB]

    arg is either a single number (constant loss in dB) or comma separated
    MHz:dB points, e.g. "1000:0.8,6000:2.1" as measured with a network analyzer.
    The loss is modeled as a straight line in f through the points (least squares
    for more than 2), extrapolated over the full range and never below 0 dB.
    """
    if arg is None:
        return lambda f: 0.0
    if ":" not in arg:
        loss = float(arg)
        return lambda f: loss

    pts = []
    for p in arg.split(","):
        f_mhz, loss = p.split(":")
        pts.append((float(f_mhz) * MHZ, float(loss)))
    if len(pts) < 2 or len({f for f, _ in pts}) < 2:
        sys.exit("--cable-loss: need at least 2 different frequencies, e.g. 1000:0.8,6000:2.1")

    n = len(pts)
    f_mean = sum(f for f, _ in pts) / n
    l_mean = sum(l for _, l in pts) / n
    slope = sum((f - f_mean) * (l - l_mean) for f, l in pts) / sum((f - f_mean) ** 2 for f, _ in pts)
    offset = l_mean - slope * f_mean
    print(f"cable loss: {offset:.2f} dB + {slope * 1e9:.3f} dB/GHz "
          f"({offset + slope * 12.5 * MHZ:.2f} dB @ 12.5 MHz, {offset + slope * 6000 * MHZ:.2f} dB @ 6 GHz)")
    return lambda f: max(0.0, offset + slope * f)


def build_table(data, freqs, codes):
    """Table in 0.5 dB units"""
    return [[int(round(2 * data[(f, c)])) for c in codes] for f in freqs]


def errors(data, freqs, codes, tab, points):
    """interpolation errors [dB] (unrounded) and displayed errors [dB] (integer dBm)"""
    f_khz = [f // 1000 for f in freqs]
    e_int, e_disp = [], []
    for f, c in points:
        meas = data[(f, c)]
        e_int.append(interp_x2(f_khz, codes, tab, f, c) / 131072 - meas)
        e_disp.append(interp_dbm(f_khz, codes, tab, f, c) - meas)
    return e_int, e_disp


def report(name, data, freqs, codes, tab, points, min_dbm):
    # Very low levels are hard to measure and less interesting, report them separately
    points = [p for p in points if data[p] >= min_dbm]
    for label, sel in (("<= 1 GHz", lambda f: f <= 1000 * MHZ), ("full range", lambda f: True)):
        pts = [p for p in points if sel(p[0])]
        if not pts:
            continue
        e_int, e_disp = errors(data, freqs, codes, tab, pts)
        rms = math.sqrt(sum(e * e for e in e_int) / len(e_int))
        print(f"  {name:10s} {label:10s}: interpolation max {max(map(abs, e_int)):4.2f} dB, "
              f"rms {rms:4.2f} dB | displayed (integer dBm) max {max(map(abs, e_disp)):4.2f} dB "
              f"({len(pts)} points)")


def cmd_fit(args):
    rows = load_csv(args.csv)
    if not rows:
        sys.exit(f"no data in {args.csv}")
    loss = load_cable_loss(args.cable_loss)
    data = {(r["f_hz"], r["code"]): r["dbm_raw"] + loss(r["f_hz"]) for r in rows}
    is_val = {r["f_hz"]: r["validation"] for r in rows}

    # Use the grid frequencies where all codes have been measured
    all_f = sorted(is_val)
    freqs = [f for f in all_f if not is_val[f] and all((f, c) in data for c in CODES)]
    val_freqs = [f for f in all_f if is_val[f]]
    if len(freqs) < 2:
        sys.exit("need at least 2 completely measured grid frequencies")
    missing = [f for f in all_f if not is_val[f] and f not in freqs]
    if missing:
        print("incomplete grid frequencies, ignored:", [f / MHZ for f in missing])

    # Greedy code selection: add the code with the worst interpolation error
    # until the error on the grid is below the target.
    grid_pts = [(f, c) for f in freqs for c in CODES]
    codes = [0, 63]
    while True:
        tab = build_table(data, freqs, codes)
        e_int, _ = errors(data, freqs, codes, tab, grid_pts)
        worst = max(range(len(grid_pts)), key=lambda k: abs(e_int[k]))
        if abs(e_int[worst]) <= args.max_err or len(codes) == len(CODES):
            break
        # add the code of the worst point
        if grid_pts[worst][1] in codes:
            break  # error comes from the 0.5 dB quantization, nothing to gain
        codes = sorted(set(codes) | {grid_pts[worst][1]})

    tab = build_table(data, freqs, codes)
    print(f"{len(freqs)} frequencies x {len(codes)} codes: {codes}")
    report("grid", data, freqs, codes, tab, grid_pts, args.min_dbm)
    val_pts = [(f, c) for f in val_freqs for c in CODES if (f, c) in data]
    if val_pts:
        report("validation", data, freqs, codes, tab, val_pts, args.min_dbm)
    else:
        print("  no validation frequencies measured")

    write_header(args, freqs, codes, tab)


def write_header(args, freqs, codes, tab):
    lines = [
        "// Output power calibration table for RFoutA",
        "// Generated by util/power_cal.py, do not edit",
        f"// Date: {time.strftime('%Y-%m-%d')}, data: {os.path.basename(args.csv)}, "
        f"cable loss [dB or MHz:dB]: {args.cable_loss or 0}",
        "#pragma once",
        "#include <stdint.h>",
        "",
        "#define POWER_CAL_VALID 1",
        f"#define POWER_CAL_N_F {len(freqs)}",
        f"#define POWER_CAL_N_CODE {len(codes)}",
        "",
        "// Frequency axis [kHz]",
        "static const uint32_t power_cal_f_khz[POWER_CAL_N_F] = {",
        "    " + ", ".join(str(f // 1000) for f in freqs) + ",",
        "};",
        "",
        "// OUTA_PWR register code axis",
        "static const uint32_t power_cal_code[POWER_CAL_N_CODE] = {",
        "    " + ", ".join(str(c) for c in codes) + ",",
        "};",
        "",
        "// Output power in 0.5 dBm units [frequency][code]",
        "static const int8_t power_cal_dbm_x2[POWER_CAL_N_F][POWER_CAL_N_CODE] = {",
    ]
    for f, row in zip(freqs, tab):
        lines.append("    {" + ", ".join(f"{v:4d}" for v in row) + f"}},  // {f / MHZ:g} MHz")
    lines.append("};")
    with open(args.out, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", os.path.normpath(args.out))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)

    m = sub.add_parser("measure", help="sweep PWR codes and frequencies, measure with the MDO4000")
    m.add_argument("--scope", required=True, help="scope address: host[:port], default port 4000")
    m.add_argument("--port", help="clock_box serial port (default: auto-detect)")
    m.add_argument("--csv", default=DEFAULT_CSV, help="output file, appended to (default: %(default)s)")
    m.add_argument("--span", type=float, default=10e6, help="RF span [Hz] (default: %(default)g)")
    m.add_argument("--settle", type=float, default=0.05, help="wait after setting PWR [s]")
    m.add_argument("--no-validation", action="store_true", help="skip the validation frequencies")

    f = sub.add_parser("fit", help="generate the firmware calibration table")
    f.add_argument("--csv", default=DEFAULT_CSV, help="measured data (default: %(default)s)")
    f.add_argument("--cable-loss", help="cable loss to add: constant [dB] or MHz:dB points, e.g. 1000:0.8,6000:2.1 "
                   "(straight line in f through the points)")
    f.add_argument("--max-err", type=float, default=0.5, help="target interpolation error on the grid [dB]")
    f.add_argument("--min-dbm", type=float, default=-40, help="ignore levels below this in the error report")
    f.add_argument("--out", default=DEFAULT_HEADER, help="generated header (default: %(default)s)")

    args = p.parse_args()
    try:
        {"measure": cmd_measure, "fit": cmd_fit}[args.cmd](args)
    except KeyboardInterrupt:
        print("\ninterrupted. Run the same command again to resume.")


if __name__ == "__main__":
    main()
