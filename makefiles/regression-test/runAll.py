import fnmatch
import getopt
import glob
import os
import queue
import sys
import threading
import time
import traceback

import TestLib


def runOne(name, inputs, output):
    module = __import__(name)
    ifn = os.path.join(inputs, name + ".inp")
    ofn = os.path.join(output, name + ".out")

    driverClass = module.Driver

    return TestLib.runDriverClass(driverClass, ifn, ofn)


def worker(jobs, inputs, output, results, lock, stop):
    # Each worker thread takes the next test driver from the queue as soon as it
    # has finished the previous one, until the queue is empty (or we are stopped).
    while not stop.is_set():
        try:
            name = jobs.get_nowait()
        except queue.Empty:
            return

        with lock:
            print("==============================================================")
            print("Running tests for %s" % name)
            print("Writing to %s/%s.out" % (output, name))
            print("==============================================================")

        started = time.time()
        error = None
        try:
            success = runOne(name, inputs, output)
        except Exception:
            success = False
            error = traceback.format_exc()
        elapsed = time.time() - started

        with lock:
            if error:
                print("%s: raised an exception:" % name)
                print(error)
            print("%s: %s (%.1fs)" % (name, "ok" if success else "*** FAILED ***", elapsed))
            results.append((name, bool(success)))


def main(drivers, inputs, output, startup=None, service=None,
         logging=False, timing=False, repeats=1, jobs=1, serial=None):

    sys.path.insert(0, drivers)

    if not(os.path.isdir(output)):
        print("creating directory %s" % output)
        os.makedirs(output)

    pythonPath = os.pathsep.join([item for item in os.getenv("PYTHONPATH", "").split(os.pathsep)
                                  if not "regression-test" in item])
    print("PYTHONPATH=%s" % pythonPath)

    if service is not None:
        svc = __import__(service)
    else:
        logging = False
        timing = False

    if startup:
        try:
            exec(startup)
        except:
            print("failed to execute startup:", startup)
            raise

    if logging:
        lfn = "%s.log" % service
        svc.start_logging(lfn)

    if timing:
        svc.start_timing()

    names = sorted(os.path.basename(fn)[:-3]
                   for fn in glob.glob(os.path.join(drivers, "*.py")))

    # drivers which cannot run alongside any other are run first, one at a time
    serialNames = []
    for pattern in (serial or []):
        matches = [name for name in names if fnmatch.fnmatch(name, pattern)]
        if not matches:
            raise RuntimeError("--serial: '%s' does not match any test driver" % pattern)
        serialNames.extend(name for name in matches if name not in serialNames)
    parallelNames = [name for name in names if name not in serialNames]

    results = []                        # (name, success), appended under lock
    lock = threading.Lock()             # protects results and the printing
    stop = threading.Event()

    def runPool(poolNames, threadCount):
        pending = queue.Queue()
        for name in poolNames:
            pending.put(name)

        threadCount = max(1, min(threadCount, len(poolNames)))

        if threadCount == 1:
            # one at a time: run on the calling (main) thread, exactly as the
            # script did before it had threads
            try:
                worker(pending, inputs, output, results, lock, stop)
            except KeyboardInterrupt:
                print("interrupted")
                stop.set()
            return

        threads = [threading.Thread(target=worker,
                                    args=(pending, inputs, output, results, lock, stop),
                                    name="test-%d" % i)
                   for i in range(threadCount)]

        for t in threads:
            t.start()

        try:
            for t in threads:
                while t.is_alive():     # a timeout keeps Ctrl-C working while we wait
                    t.join(0.5)
        except KeyboardInterrupt:
            print("interrupted - waiting for the tests which are running to finish")
            stop.set()
            for t in threads:
                t.join()

    if serialNames:
        print("running %d test drivers one at a time: %s" % (len(serialNames), ", ".join(serialNames)))
        runPool(serialNames, 1)
    if not stop.is_set() and parallelNames:
        runPool(parallelNames, jobs)

    count = len(results)
    good = sum(1 for name, success in results if success)
    failed = sorted(name for name, success in results if not success)

    print()
    print("%s succeeded out of %s test drivers" % (good, count))
    if failed:
        print("failed: %s" % ", ".join(failed))
    print()

    if logging:
        print("closing logfile: %s" % lfn)
        svc.stop_logging()

    if timing:
        TestLib.printTimings(svc.get_timings())

    time.sleep(1)

    return not failed and count == len(names)


if __name__ == "__main__":

    print("python.exe: %s" % sys.executable)

    # runs all the python scripts in the drivers directory
    # using inputs from the inputs directory and writing the
    # results to the output directory

    kwargs = {}
    opts, args = getopt.getopt(sys.argv[1:], "wN:j:",
                               ["startup=", "service=", "logging", "timing", "serial="])
    if len(args) != 3:
        raise RuntimeError(
            "%s: Expect [drivers] [inputs] [output] on command line" %
            (sys.argv[0]))

    for opt in opts:
        if opt[0] == "-w": input("Enter to continue")
        elif opt[0] == "--startup": kwargs["startup"] = opt[1]
        elif opt[0] == "--service": kwargs["service"] = opt[1]
        elif opt[0] == "--logging": kwargs["logging"] = True
        elif opt[0] == "--timing": kwargs["timing"] = True
        elif opt[0] == "-N": kwargs["repeats"] = int(opt[1])
        elif opt[0] == "-j": kwargs["jobs"] = int(opt[1])
        elif opt[0] == "--serial": kwargs["serial"] = [x for x in opt[1].split(",") if x]

    ok = main(*args, **kwargs)
    sys.exit(0 if ok else 1)
