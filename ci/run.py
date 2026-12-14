#!/usr/bin/env python3
"""Build SPI and run every native test plus the Python extension smoke tests."""
import argparse
import contextlib
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
import shutil
from pathlib import Path
import subprocess
import sys
import threading
import shutil
import datetime
import socket
import subprocess
import time
import csv
import glob
import signal
from collections import Counter, defaultdict

ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / 'test-results'

shutil.rmtree(RESULTS, ignore_errors=True)

MAKEFILES_PYTHON = ROOT / 'makefiles/python'

sys.path.insert(0, str(MAKEFILES_PYTHON))
import vsVersions

def configuration(python_tag):
    log = RESULTS / 'configuration.log'
    print("getting local configuration", flush=True)
    with log.open('w', encoding='utf-8') as output:
        version = f'{sys.version_info.major}.{sys.version_info.minor}'
        output.write("version=%s\n" % version)
        config = {'linux': 'linux64', 'darwin': 'macos64', 'win32': 'win64'}[sys.platform]
        output.write("config=%s\n" % config)
        tag = python_tag or (version.replace('.', '') if sys.platform == 'win32' else version)
        output.write("tag=%s\n" % tag)
        args = [f'SARTORIAL_CONFIG={config}', f'PY_VERSION={tag}',
                f'G_PYTHON={Path(sys.executable).as_posix()}']
        make = 'make'
        if sys.platform == 'win32':
            cygwin = ROOT / 'makefiles/cygwin64/bin'
            os.environ['PATH'] = str(cygwin) + os.pathsep + os.environ['PATH']
            make = str(cygwin / 'make.exe')
            args.append("G_NO_MAKE_XLADDIN=1")
            with contextlib.redirect_stdout(output):
                args += vsVersions.get_contents()
            abi = 'Release'
        else:
            abi = 'Release-' + config
        return make, args, abi, tag

def create_site_mk(args):
    """site.mk file is not in source control but will be read by all the makefiles if it exists"""
    log = RESULTS / 'create-site-mk.log'
    site_mk = ROOT / 'makefiles/config/site.mk'
    print("writing", site_mk)
    lfp = log.open('w', encoding='utf-8')
    with site_mk.open('w', encoding='utf-8', newline='\n') as fp:
        lfp.write("Creating temporary site.mk file with the following content:\n\n")
        fp.write("# Temporary site.mk file as part of ci build process\n\n")
        print()
        for arg in args:
            print(arg)
            fp.write("%s\n" % arg)
            lfp.write("%s\n" % arg)
        fp.write("\n")
        lfp.write("\n")
    lfp.close()
    print()

def remove_site_mk():
    site_mk = ROOT / 'makefiles/config/site.mk'
    print("removing", site_mk)
    os.remove(site_mk)

def run(name, command, timeout=1200, cwd=ROOT, env=None, live=False):
    log = RESULTS / (name + '.log')
    print('RUN', name, flush=True)
    with log.open('w', encoding='utf-8') as output:
        output.write(' '.join(map(str, command)) + '\n')
        output.flush()
        proc = subprocess.Popen(command, cwd=cwd, env=env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors='replace', bufsize=1)
        timed_out = threading.Event()

        def expire():
            timed_out.set()
            proc.kill()

        timer = threading.Timer(timeout, expire)
        timer.start()
        try:
            for line in proc.stdout:
                output.write(line)
                output.flush()
                if live:
                    sys.stdout.write(line)
                    sys.stdout.flush()
            proc.wait()
        finally:
            timer.cancel()
        if timed_out.is_set():
            output.write(f'\nTimed out after {timeout} seconds\n')
        success = proc.returncode == 0 and not timed_out.is_set()
    print(('PASS' if success else 'FAIL'), name, flush=True)
    if not success and not live:
        print('\n'.join(log.read_text(errors='replace').splitlines()[-60:]), flush=True)
    return success

@contextmanager
def fetch_proxy():
    # The legacy curl test uses a fixed public HTTP URL. Answer it locally in
    # CI so the test needs only its missing callback argument fixed upstream.
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path.endswith("/missing"):
                payload = b'SPI missing fixture\n'
                self.send_response(404)
            else:
                payload = b'SPI curl fixture\n'
                self.send_response(200)
            self.send_header('Content-Length', str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, *args):
            pass

    with ThreadingHTTPServer(('127.0.0.1', 0), Handler) as server:
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        try:
            yield f'http://127.0.0.1:{server.server_port}'
        finally:
            server.shutdown()
            worker.join()

def port_in_use(port):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        # bind the wildcard address so a server on 0.0.0.0 or 127.0.0.1 both conflict
        # do NOT set SO_REUSEADDR: on Windows it lets a second socket share the port
        s.bind(("0.0.0.0", port))
        return False
    except OSError:
        return True
    finally:
        s.close()

def start_udp_server_if_needed(port):
    """returns the Popen object if we started a server, otherwise None"""
    if port_in_use(port):
        print("UDP server already running on port {%s} - leaving it alone" % port)
        return None

    SERVER_SCRIPT = ROOT / "recorder/udp_json_server.py"
    LOG_DIR = RESULTS / "logs"
    LOG = RESULTS / 'udp-json-server.log'

    with LOG.open('w', encoding='utf-8') as output:

        # when starting (Windows only needs the flag; harmless to omit elsewhere)
        flags = subprocess.CREATE_NEW_PROCESS_GROUP if sys.platform == "win32" else 0
        proc = subprocess.Popen([sys.executable, str(SERVER_SCRIPT), "--port", str(port),
                                 "--log-dir", str(LOG_DIR), "--debug"],
                                stdout=output, stderr=subprocess.STDOUT,
                                creationflags=flags)

        # wait until it has really bound the port (or died)
        deadline = time.time() + 10
        while time.time() < deadline:
            if proc.poll() is not None:
                raise RuntimeError("UDP server exited early with code %s" %
                                   proc.returncode)
            if port_in_use(port):
                print("started UDP server (pid %s)" % proc.pid)
                return proc
            time.sleep(0.1)
        proc.kill()
        raise RuntimeError("UDP server did not start listening within 10 seconds")

def stop_udp_server(proc):
    if proc is None:
        return

    print("stopping the UDP server")

    if sys.platform == "win32":
        proc.send_signal(signal.CTRL_BREAK_EVENT)
    else:
        proc.terminate()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()

def check_recording_dir(directory, expected, check_order=True):
    """
    Aggregates the rows of the YYYY-MM-DD-*.csv files in directory and compares the
    summed count per function with expected (a dict: function -> count, including
    "RECORDING:START" and "RECORDING:STOP" entries).

    Per (file, pid): the first row must be a START, and once a STOP has been seen
    nothing else may follow it unless it is a new START (re-used pid).
    A missing STOP is not an error here - give expected a lower STOP count instead.

    Returns a list of problem strings (empty if all is well).
    """
    problems = []
    pattern = os.path.join(directory, "[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]-*.csv")
    files = sorted(glob.glob(pattern))
    if not files:
        problems.append("no files matching %s" % pattern)

    totals = Counter()
    for fn in files:
        state = {}                       # pid -> "running" or "stopped"
        with open(fn, newline="") as f:
            for row in csv.DictReader(f):
                func, pid = row["function"], row["pid"]
                totals[func] += int(float(row["count"]))

                if not check_order:
                    continue

                is_start = func.startswith("RECORDING:START")
                is_stop = func.startswith("RECORDING:STOP")
                where = "%s pid %s" % (os.path.basename(fn), pid)

                if is_start:
                    state[pid] = "running"         # also begins a re-used pid
                elif pid not in state:
                    problems.append("%s: '%s' before any START" % (where, func))
                elif state[pid] == "stopped":
                    problems.append("%s: '%s' after STOP" % (where, func))
                elif is_stop:
                    state[pid] = "stopped"

    for func in sorted(set(totals) | set(expected)):
        got, want = totals.get(func, 0), expected.get(func, 0)
        if got != want:
            problems.append("%s: count %d, expected %d" % (func, got, want))
    return problems

def actions(opts, make, args, abi, tag):
    create_site_mk(args)

    command = [make, f'-j{opts.jobs}', '-s']

    start_time = datetime.datetime.now()

    if not run('cversion',
           [*command, '-C', 'makefiles/cversion', 'run'], live=True):
        return 1

    if not opts.skip_build:
        if sys.platform == 'win32':
            if not run('build-dependency-generator', [*command, "gendep"], timeout=1800):
                return 1
        if not run('build-all', [*command], timeout=1800, live=True):
            return 1
    failures = []
    for directory in ('test/lib', 'test/config', 'test/dll'):
        if not run(directory.replace('/', '-') + '-build', [*command, '-C', directory]):
            return 1

    test_env = os.environ.copy()
    with fetch_proxy() as proxy:
        # the point of this is that any URL reads will be handled internally
        for key in list(test_env):
            if key.lower() in ('http_proxy', 'https_proxy', 'all_proxy', 'no_proxy'):
                del test_env[key]
        test_env['http_proxy'] = proxy
        test_env['no_proxy'] = ''

        test_errors = False
        for source in sorted((ROOT / 'test').glob('test*.cpp')):
            if not run(source.stem + '-build',
                   [make, '-j1', '-C', 'test', 'run', 'NAME=' + source.stem], 120, env=test_env):
                test_errors = True
        if test_errors: return 1

    if not run('python-smoke', [sys.executable, str(ROOT / 'ci/python_smoke.py'),
                                '--root', str(ROOT), '--abi', abi, '--python-tag', tag], 60):
        failures.append('python-smoke')

    remove_site_mk()
    end_time = datetime.datetime.now()

    summary = {'failed': failures, 'native_test_programs': len(list((ROOT / 'test').glob('test*.cpp'))),
               'started': start_time.strftime('%Y-%m-%d %H:%M:%S'),
               'finished': end_time.strftime('%Y-%m-%d %H:%M:%S'),
               'python': sys.version, 'platform': sys.platform, 'abi': abi, 'python_tag': tag}
    (RESULTS / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(json.dumps(summary, indent=2))

    return int(bool(failures))

def check_recording():
    csv_expected = {
        "CLASS:ClassA" : 2,
        "CLASS:ClassB" : 2,
        "CLASS:testlib.Data" : 3,
        "CLASS:testlib.Outer" : 1,
        "CLASS:testlib.SubData" : 3,
        "FunctionA" : 2,
        "FunctionB" : 6,
        "FunctionC" : 4,
        "IntermediateRecording" : 1,
        "RECORDING:START:1.0.0.0" : 5,
        "RECORDING:START:1.2.3.4" : 2,
        "RECORDING:STOP:1.0.0.0" : 5,
        "RECORDING:STOP:1.2.3.4" : 2,
        "Recording" : 1 }

    udp_expected = {
        "CLASS:ClassA" : 2,
        "CLASS:ClassB" : 2,
        "FunctionA" : 2,
        "FunctionB" : 6,
        "FunctionC" : 4,
        "IntermediateRecording" : 1,
        "RECORDING:START:1.2.3.4" : 2,
        "RECORDING:STOP:1.2.3.4" : 2,
        "Recording" : 1 }

    if sys.platform != "win32":
        csv_expected["ChildB"] = 1
        csv_expected["ParentA"] = 1
        csv_expected["ParentC"] = 1
        csv_expected["RECORDING:START:1.2.3.4"] = 4
        csv_expected["RECORDING:STOP:1.2.3.4"] = 4

        udp_expected["ChildB"] = 1
        udp_expected["ParentA"] = 1
        udp_expected["ParentC"] = 1
        udp_expected["RECORDING:START:1.2.3.4"] = 4
        udp_expected["RECORDING:STOP:1.2.3.4"] = 4

    csv_problems = check_recording_dir(RESULTS, csv_expected, check_order=True)

    # there is a small chance that the datagrams are published out of sequence to that
    # in which they were sent - hence we don't check the order of the CSV files
    udp_problems = check_recording_dir(RESULTS / "logs", udp_expected, check_order=False)

    if len(csv_problems) or len(udp_problems):
        print("failures detected in recording - errors written to recording_error.log")

        with open(RESULTS / "recording_error.log", 'w', newline='\n') as efp:
            for prob in csv_problems:
                efp.write("csv: %s\n" % prob)
                print("csv: %s" % prob)

            for prob in udp_problems:
                efp.write("udp: %s\n" % prob)
                print("udp: %s" % prob)
        return 1

    print("no failures detected in recording")
    return 0

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--skip-build', action='store_true', help='Use existing runtime libraries')
    parser.add_argument('--python-tag', help='Override the makefile Python version, e.g. 3-abi')
    parser.add_argument('--make-arg', action='append', default=[], help='Additional make variable assignment')
    opts = parser.parse_args()
    RESULTS.mkdir(exist_ok=True)
    make, args, abi, tag = configuration(opts.python_tag)
    args.extend(opts.make_arg)

    udp_server = start_udp_server_if_needed(5555)

    try:
        failed = actions(opts, make, args, abi, tag)
    finally:
        stop_udp_server(udp_server)

    if check_recording():
        failed = 1

    return failed

if __name__ == '__main__':
    raise SystemExit(main())
