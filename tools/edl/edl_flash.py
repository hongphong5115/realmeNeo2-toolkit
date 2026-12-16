"""Qualcomm EDL 9008 fast-polling flasher for Realme GT Neo 2 (RMX3370)."""

import argparse
import re
import subprocess
import sys
import time
import winreg
from pathlib import Path

QPST_BIN = Path(r"C:\Program Files (x86)\Qualcomm\QPST\bin")
QSAHARA = QPST_BIN / "QSaharaServer.exe"
FH_LOADER = QPST_BIN / "fh_loader.exe"
DEFAULT_PROGRAMMER = Path(__file__).resolve().parent / "prog_firehose_ddr4_fwupdate.elf"


def get_serial_ports() -> set[str]:
    ports: set[str] = set()
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DEVICEMAP\SERIALCOMM") as key:
            i = 0
            while True:
                try:
                    _, val, _ = winreg.EnumValue(key, i)
                    ports.add(str(val))
                    i += 1
                except OSError:
                    break
    except OSError:
        pass
    return ports


def find_9008_port() -> str | None:
    active_ports = get_serial_ports()
    if not active_ports:
        return None

    usb_9008_key = r"SYSTEM\CurrentControlSet\Enum\USB\VID_05C6&PID_9008"
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, usb_9008_key) as root:
            idx = 0
            while True:
                try:
                    inst = winreg.EnumKey(root, idx)
                    idx += 1
                except OSError:
                    break
                try:
                    with winreg.OpenKey(root, f"{inst}\\Device Parameters") as dp:
                        port_name, _ = winreg.QueryValueEx(dp, "PortName")
                        if port_name in active_ports:
                            return str(port_name)
                except OSError:
                    continue
    except OSError:
        pass

    cmd = [
        "powershell",
        "-NoProfile",
        "-Command",
        "Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | "
        "Where-Object { $_.FriendlyName -match '9008|QDLoader' } | "
        "Select-Object -ExpandProperty FriendlyName",
    ]
    try:
        res = subprocess.run(cmd, capture_output=True, text=True, timeout=5)
        for line in res.stdout.splitlines():
            m = re.search(r"\((COM\d+)\)", line)
            if m and m.group(1) in active_ports:
                return m.group(1)
    except Exception:
        pass
    return None


def wait_for_9008(poll_interval: float = 0.15, timeout: float = 300.0) -> str:
    print(f"[*] Dang cho thiet bi Qualcomm EDL 9008 (polling moi {poll_interval}s, timeout {int(timeout)}s)...", flush=True)
    deadline = time.monotonic() + timeout
    while True:
        port = find_9008_port()
        if port:
            print(f"[+] Phat hien EDL 9008 tai {port}!", flush=True)
            return port
        if time.monotonic() >= deadline:
            raise TimeoutError(f"Het thoi gian cho ({int(timeout)}s) ma khong thay thiet bi EDL 9008.")
        time.sleep(poll_interval)


def run_step(cmd: list[str], cwd: Path) -> int:
    print(f">>> {' '.join(cmd)}", flush=True)
    proc = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True)
    if proc.stdout:
        print(proc.stdout.strip(), flush=True)
    if proc.stderr:
        print(proc.stderr.strip(), file=sys.stderr, flush=True)
    return proc.returncode


def main() -> int:
    parser = argparse.ArgumentParser(description="Poll for EDL 9008 and flash via QSaharaServer + fh_loader.")
    parser.add_argument("--search-path", required=True, help="Directory containing XML and image files.")
    parser.add_argument("--xml", required=True, help="Comma-separated XML filenames to send via --sendxml.")
    parser.add_argument("--programmer", default=str(DEFAULT_PROGRAMMER), help="Path to Firehose programmer ELF.")
    parser.add_argument("--memory", default="ufs", choices=("ufs", "emmc"), help="Memory type.")
    parser.add_argument("--reset", action="store_true", help="Reset device after flashing.")
    parser.add_argument("--timeout", type=float, default=300.0, help="Polling timeout in seconds.")
    parser.add_argument("--poll-interval", type=float, default=0.15, help="Polling interval in seconds.")
    args = parser.parse_args()

    search_path = Path(args.search_path).resolve()
    programmer = Path(args.programmer).resolve()
    if not programmer.exists():
        print(f"[!] Khong tim thay programmer: {programmer}", file=sys.stderr, flush=True)
        return 2
    if not QSAHARA.exists() or not FH_LOADER.exists():
        print(f"[!] Khong tim thay QPST tools tai {QPST_BIN}", file=sys.stderr, flush=True)
        return 2

    try:
        port = wait_for_9008(poll_interval=args.poll_interval, timeout=args.timeout)
    except TimeoutError as exc:
        print(f"[!] {exc}", file=sys.stderr, flush=True)
        return 3

    rc = run_step([str(QSAHARA), "-p", rf"\\.\{port}", "-s", f"13:{programmer}"], cwd=search_path)
    if rc != 0:
        print(f"[!] QSaharaServer that bai (exit={rc})", file=sys.stderr, flush=True)
        return rc

    time.sleep(0.5)

    fh_cmd = [
        str(FH_LOADER),
        f"--port=\\\\.\\{port}",
        f"--memoryname={args.memory}",
        f"--search_path={search_path}",
        f"--sendxml={args.xml}",
        "--noprompt",
        "--showpercentagecomplete",
        "--zlpawarehost=1",
    ]
    if args.reset:
        fh_cmd.append("--reset")

    rc = run_step(fh_cmd, cwd=search_path)
    if rc == 0:
        print("[+] Flash EDL hoan tat thanh cong!", flush=True)
    else:
        print(f"[!] fh_loader that bai (exit={rc})", file=sys.stderr, flush=True)
    return rc


if __name__ == "__main__":
    sys.exit(main())
