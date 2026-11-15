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

USE_VALGRIND = "--valgrind" in sys.argv

def run_test(input_path):
    base_name = os.path.splitext(os.path.basename(input_path))[0]
    exp_out_path = os.path.join(EXP_OUT_DIR, f"{base_name}.out")
    exp_rc_path = os.path.join(EXP_RC_DIR, f"{base_name}.rc")
    temp_code_path = "temp_out.ifjcode26"

    expected_rc = 0
    if os.path.exists(exp_rc_path):
        with open(exp_rc_path, "r") as f:
            expected_rc = int(f.read().strip())

    cmd = [COMPILER]
    if USE_VALGRIND:
        cmd = [
            "valgrind",
            "--leak-check=full",
            "--show-leak-kinds=all",
            "--error-exitcode=99",
            COMPILER
        ]

    with open(input_path, "r") as infile, open(temp_code_path, "w") as codefile:
        comp_proc = subprocess.run(
            cmd,
            stdin=infile,
            stdout=codefile,
            stderr=subprocess.PIPE,
            text=True
        )

    actual_rc = comp_proc.returncode

    if USE_VALGRIND and actual_rc == 99:
        print(f"{RED}[LEAK]{RESET} {base_name} -> Valgrind nasiel uniky pamate alebo chyby!")
        print(comp_proc.stderr.strip())
        return False

    if actual_rc != expected_rc:
        print(f"{RED}[FAIL]{RESET} {base_name} -> Zly navratovy kod! Ocakavany: {expected_rc}, Realny: {actual_rc}")
        if comp_proc.stderr:
            print(f"       Stderr: {comp_proc.stderr.strip()}")
        return False

    if expected_rc != 0:
        print(f"{GREEN}[PASS]{RESET} {base_name} (Spravne zachytena chyba {expected_rc})")
        return True

    interp_proc = subprocess.run(
        [INTERPRETER, temp_code_path],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )

    if interp_proc.returncode != 0:
        print(f"{RED}[FAIL]{RESET} {base_name} -> Chyba v interprete ic26int (RC={interp_proc.returncode})!")
        print(f"       Stderr: {interp_proc.stderr.strip()}")
        return False

    expected_out = ""
    if os.path.exists(exp_out_path):
        with open(exp_out_path, "r") as f:
            expected_out = f.read()

    if interp_proc.stdout != expected_out:
        print(f"{RED}[FAIL]{RESET} {base_name} -> Vystup sa nezhoduje!")
        print(f"       Ocakavany: {repr(expected_out)}")
        print(f"       Realny:    {repr(interp_proc.stdout)}")
        return False

    print(f"{GREEN}[PASS]{RESET} {base_name}")
    return True

def main():
    if not os.path.exists(COMPILER):
        print(f"{RED}Chyba: Prekladac '{COMPILER}' neexistuje. Najprv spusti 'make'!{RESET}")
        return

    test_files = sorted(glob.glob(os.path.join(INPUT_DIR, "*.ifj26")))
    if not test_files:
        print(f"{YELLOW}Ziadne testovacie subory v {INPUT_DIR}!{RESET}")
        return

    mode = "s Valgrindom" if USE_VALGRIND else "bez Valgrindu"
    print(f"Spustam {len(test_files)} testov ({mode})...\n" + "-" * 45)
    passed = 0
    for test_file in test_files:
        if run_test(test_file):
            passed += 1

    if os.path.exists("temp_out.ifjcode26"):
        os.remove("temp_out.ifjcode26")

    print("-" * 45)
    color = GREEN if passed == len(test_files) else RED
    print(f"Vysledok: {color}{passed}/{len(test_files)} testov preslo.{RESET}")

if __name__ == "__main__":
    main()