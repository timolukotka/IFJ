# project IFJ26 compiler, author: <xslanip00>

import os
import sys
import subprocess
import glob

COMPILER = "./compiler"
INTERPRETER = "./ic26int"

INPUT_DIR = "tests/inputs"
EXP_OUT_DIR = "tests/expected_out"
EXP_RC_DIR = "tests/expected_rc"

GREEN = "\033[92m"
RED = "\033[91m"
YELLOW = "\033[93m"
RESET = "\033[0m"

# enable Valgrind or filter by test name
USE_VALGRIND = "--valgrind" in sys.argv
FILTER = next((arg for arg in sys.argv[1:] if not arg.startswitch("--")), None)

def run_test(input_path):
    """Runs a single test case and returns True if it passes, False otherwise."""
    base_name = os.path.splitext(os.path.basename(input_path))[0]
    exp_out_path = os.path.join(EXP_OUT_DIR, f"{base_name}.out")
    exp_rc_path = os.path.join(EXP_RC_DIR, f"{base_name}.rc")
    temp_code_path = "temp_out.ifjcode26"

    # load expected return code from .rc file
    expected_rc = 0
    if os.path.exists(exp_rc_path):
        with open(exp_rc_path, "r", encoding="utf-8") as f:
            expected_rc = int(f.read().strip())

    # prepare command
    cmd = [COMPILER]
    if USE_VALGRIND:
        cmd = [
            "valgrind",
            "--leak-check=full",
            "--show-leak-kinds=all",
            "--error-exitcode=99",
            COMPILER
        ]

    # run compiler: read .ifj26 from stdin and save generated code to temp file
    with open(input_path, "r", encoding="utf-8") as infile, open(temp_code_path, "w", encoding="utf-8") as codefile:
        comp_proc = subprocess.run(
            cmd,
            stdin=infile,
            stdout=codefile,
            stderr=subprocess.PIPE,
            text=True
        )

    actual_rc = comp_proc.returncode

    if USE_VALGRIND and actual_rc == 99:
        print(f"{RED}[LEAK]{RESET} {base_name} -> Valgrind detected memory leaks or errors.")
        print(comp_proc.stderr.strip())
        return False

    if actual_rc != expected_rc:
        print(f"{RED}[FAIL]{RESET} {base_name} -> Wrong return code, expected: {expected_rc}, Got: {actual_rc}.")
        if comp_proc.stderr:
            print(f"       Stderr: {comp_proc.stderr.strip()}")
        return False

    if expected_rc != 0:
        print(f"{GREEN}[PASS]{RESET} {base_name} (Correctly caught error {expected_rc}).")
        return True

    # run generated code in the reference interpreter
    stdin_data = ""
    if os.path.exists(stdin_path):
        with open(stdin_path, "r", encoding="utf-8") as f:
            stdin_data = f.read()

    interp_proc = subprocess.run(
        [INTERPRETER, temp_code_path],
        input=stdin_data,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )

    if interp_proc.returncode != 0:
        print(f"{RED}[FAIL]{RESET} {base_name} -> Interpreter ic26int failed (RC={interp_proc.returncode}).")
        print(f"       Stderr: {interp_proc.stderr.strip()}")
        return False

    # compare actual output with .out file
    expected_out = ""
    if os.path.exists(exp_out_path):
        with open(exp_out_path, "r", encoding="utf-8") as f:
            expected_out = f.read()

    if interp_proc.stdout != expected_out:
        print(f"{RED}[FAIL]{RESET} {base_name} -> Output mismatch.")
        print(f"       Expected: {repr(expected_out)}")
        print(f"       Got:    {repr(interp_proc.stdout)}")
        return False

    print(f"{GREEN}[PASS]{RESET} {base_name}")
    return True

def main():
    """Find all tests in inputs directory, runs them, and prints summary."""
    if not os.path.exists(COMPILER):
        print(f"{RED}Eroor: Compiler '{COMPILER}' not found. Run 'make' first.{RESET}")
        return

    test_files = sorted(glob.glob(os.path.join(INPUT_DIR, "*.ifj26")))
    if FILTER:
        test_files = [f for f in test_files if FILTER in os.path.basename(f)]

    if not test_files:
        print(f"{YELLOW}No test files found in {INPUT_DIR}!{RESET}")
        return

    mode = "with Valgrindom" if USE_VALGRIND else "standard"
    print(f"Running {len(test_files)} tests ({mode})...\n" + "-" * 45)

    passed = 0
    for test_file in test_files:
        if run_test(test_file):
            passed += 1

    if os.path.exists("temp_out.ifjcode26"):
        os.remove("temp_out.ifjcode26")

    print("-" * 45)
    color = GREEN if passed == len(test_files) else RED
    print(f"Result: {color}{passed}/{len(test_files)} tests passed.{RESET}")

if __name__ == "__main__":
    main()