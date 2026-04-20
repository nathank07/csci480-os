#!/usr/bin/env python3
import subprocess
import tempfile
import os
import re
import sys

PROJECT_DIR = os.path.dirname(os.path.abspath(__file__))
MCC = os.path.join(PROJECT_DIR, "mcc")
MAIN = os.path.join(PROJECT_DIR, "main")

test_cases = [
    # Basic arithmetic
    ("1 + 2", 3),
    ("10 - 3", 7),
    ("5 * 6", 30),
    ("100 / 10", 10),
    ("10 mod 3", 1),

    # Negation
    ("-5 + 10", 5),
    ("2 * -3", -6),
    ("-(-5)", 5),
    ("10 - 20", -10),

    # Parentheses and precedence
    ("(1 + 2) * 3", 9),
    ("(2 + 3) * (4 + 1)", 25),
    ("100 / 25 + 3", 7),
    ("50 / 10 * 2", 10),
    ("1 + 2 + 3 + 4 + 5", 15),
    ("100 mod 7", 2),

    # Exponents
    ("2 ^ 3", 8),
    ("3 ^ 2", 9),
    ("2 ^ 10", 1024),
    ("5 ^ 0", 1),
    ("1 ^ 100", 1),
    ("(-2) ^ 3", -8),
    ("(-2) ^ 4", 16),
    ("2 ^ 3 + 1", 9),
    ("(2 + 1) ^ 3", 27),
    ("3 ^ 2 * 2", 18),

    # Zero edge cases
    ("0 + 0", 0),
    ("0 - 0", 0),
    ("0 * 5", 0),
    ("5 * 0", 0),
    ("0 * 0", 0),
    ("0 / 1", 0),
    ("0 / 5", 0),
    ("0 mod 3", 0),
    ("0 ^ 5", 0),

    # Identity edge cases
    ("1 * 1", 1),
    ("1 * 100", 100),
    ("-1 * -1", 1),
    ("100 / 1", 100),
    ("100 / 100", 1),
    ("7 mod 1", 0),
    ("7 mod 7", 0),

    # Negative division and mod
    ("-10 / 3", -3),
    ("10 / -3", -3),
    ("-10 / -3", 3),
    ("-10 mod 3", -1),
    ("10 mod -3", 1),
]

def to_hex_output(value):
    """Convert a signed integer to the hex format the VM prints."""
    if value < 0:
        value = value & 0xFFFFFFFF
    return format(value, 'x')

def compile_expr(expr, output_path):
    """Compile an expression with mcc and append printr/exit."""
    with tempfile.NamedTemporaryFile(mode='w', suffix='.txt', delete=False) as f:
        f.write(expr)
        input_path = f.name

    try:
        result = subprocess.run(
            [MCC, input_path, "-o", output_path],
            capture_output=True, text=True
        )
        if result.returncode != 0:
            return False, f"mcc failed: {result.stderr}"
    finally:
        os.unlink(input_path)

    # Append printr r1 and exit — mcc leaves the result on the stack,
    # so pop it into r1 first
    with open(output_path, 'a') as f:
        f.write("\npopr r1\nprintr r1\nexit\n")

    return True, ""

def main():
    verbose = "-v" in sys.argv
    decimal = "-d" in sys.argv

    # Build the VM
    print("Building VM...")
    result = subprocess.run(["make", "-C", PROJECT_DIR], capture_output=True, text=True)
    if result.returncode != 0:
        print(f"Build failed:\n{result.stderr}")
        sys.exit(1)

    # Compile all expressions
    midasm_files = []
    expected = {}

    with tempfile.TemporaryDirectory() as tmpdir:
        for i, (expr, value) in enumerate(test_cases):
            path = os.path.join(tmpdir, f"test_{i}.midasm")
            ok, err = compile_expr(expr, path)
            if not ok:
                print(f"FAIL (compile): {expr} -> {err}")
                continue
            midasm_files.append(path)
            expected[path] = (expr, value)

        # Run all files through the VM at once (streamed loading)
        print(f"Running {len(midasm_files)} tests through VM...\n")
        result = subprocess.run(
            [MAIN] + midasm_files,
            capture_output=True, text=True, timeout=30
        )

        output = result.stdout

        # Map PID to file path from "Added pid: X" lines (in order of loading)
        added_pids = re.findall(r'Added pid: (\w+)', output)

        # Map PID to its printed value from "Processing PID: X <VALUE>"
        # Take the LAST non-empty output per PID (the final result before exit)
        pid_output = {}
        if decimal:
            for pid, val in re.findall(r'Processing PID: (\w+) <(-?\d+)>', output):
                pid_output[pid] = val
        else:
            for pid, val in re.findall(r'Processing PID: (\w+) <([0-9a-fA-F]+)>', output):
                pid_output[pid] = val

        passed = 0
        failed = 0

        for i, (expr, value) in enumerate(test_cases):
            if decimal:
                str_expected = str(value)
            else:
                str_expected = to_hex_output(value)
            if i < len(added_pids):
                pid = added_pids[i]
                got = pid_output.get(pid)
                if got == str_expected:
                    if decimal:
                        print(f"  PASS: {expr} = {value} [PID {pid}]")
                    else:
                        print(f"  PASS: {expr} = {value} (0x{str_expected}) [PID {pid}]")
                    passed += 1
                elif got is not None:
                    if decimal:
                        print(f"  FAIL: {expr} = {value} (expected {str_expected}, got {got}) [PID {pid}]")
                    else:
                        print(f"  FAIL: {expr} = {value} (expected 0x{str_expected}, got 0x{got}) [PID {pid}]")
                    failed += 1
                else:
                    print(f"  FAIL: {expr} = {value} (no output) [PID {pid}]")
                    failed += 1
            else:
                print(f"  FAIL: {expr} = {value} (not loaded)")
                failed += 1

        print(f"\n{passed}/{passed + failed} tests passed")
        if verbose:
            print("\nVM output:")
            print(output)
        if failed > 0:
            if not verbose:
                print("\nVM output:")
                print(output)
            sys.exit(1)

if __name__ == "__main__":
    main()
