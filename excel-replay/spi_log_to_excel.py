"""
Turns an SPI function log (start_logging/stop_logging, from Excel, Python or
C++) into an Excel workbook that replays every logged call as a live
worksheet formula.

spi_replay reads the log and provides its actions in the order they have to
happen: an object appears before any call that uses it, including objects
that were passed in but never created by a logged call. This script just
goes through those actions in order and writes a block of rows for each - a
call, or an object that has to be created: a header row, then one labelled
row for every argument (a vector runs across the row, a matrix takes a row
for each of its rows), then the result row holding the formula that calls
the same SPI Excel function. Objects used as arguments show a link to the
cell holding the handle of the object they stand for. Inputs are in column C
and results in column D so that the dependency arrows slope instead of
running straight up the sheet.

With --with-checks each call also shows the output recorded in the log and
an OK/DIFF check against the recalculated result, so the workbook doubles
as a regression test of the log.

Everything known about the classes and functions comes from the service
descriptions (.svo) found in --svo-dir: every .svo is read, those sharing a
namespace are merged (one base service plus its shared services) and a
logged name such as clib.DateListMerge is looked up in the service for its
namespace. An object that no earlier call produced is created with
  1. the class's own constructor function (the "constructor" named by the
     class, else the class-named function), when the class has one - fields
     the log does not show are left empty to take their defaults;
  2. otherwise object_make(className, baseName, fieldNames, value...);
  3. object_from_string for a class with a plain Map field.
An Excel function that returns an object takes a baseName as its last
argument.

Usage:
    py -3.12 spi_log_to_excel.py --svo-dir SVODIR [--xlo-dir DIR] LOGFILE [-o OUT.xlsx] [--open]

The Excel build writes its generator options to NAMESPACE-xlo.json (clib-xlo.json)
next to the .svo files; the file for each namespace found is read, so several
namespaces can have different options (--xlo-dir if they are elsewhere). The
keys used are funcNameSep, nameAtEnd, upperCase, nsUpperCase, noObjectFuncs,
noPrefixObjectFuncs, objectMake and objectFromString (objectToString is read but
not used yet); any other key is ignored. A namespace with no such file gets the
defaults of clib: separator '.', baseName last, no case change, object_make and
object_from_string prefixed with the namespace.

Load the service add-ins in Excel, open the workbook and recalculate
(Ctrl+Alt+F9); with --with-checks the Summary sheet shows OK/DIFF/ERROR
for every call.

spi_replay and spdoc must be installed for this Python (make install), and
openpyxl too (pip install openpyxl).

If something goes wrong
  An exception inside GenerateFunction/GenerateObject is reported by
  spi_replay without a Python traceback; the script prints the traceback and
  the function being processed first. Use --wait to attach a debugger.
  "Warning: X is not a Function, class constructor or class method" - the
  logged name was not found in the service description for its namespace
  (the first part of the name): wrong or missing .svo, or a class method
  logged differently from Class.method. The call is still written, just
  without its signature (so a NULL result loses its baseName).
  "no service description for class(es)" - those classes are made with
  object_make from their logged fields, not their own constructor.
  "used but never defined in the log" - an argument refers to an object (*N)
  that no earlier action produced; its cell says #UNRESOLVED.
What the script relies on (if a new library version breaks these, look here)
  spi_replay: ReplayLog.actions/serviceNames, ReplayFunctionAction (inputs,
  output, comment), ReplayObjectAction (inputs), ReplayMap (className, ref,
  fieldNames, get), ReplayObjectRef (ref), ReplayError (error); get() returns
  a ReplayMap for a map, None for a NULL, a list for an array (list of lists
  for a matrix).
  spdoc: Service (ns, sharedService, name, version, getClasses, getClass,
  getConstruct, CombineSharedServices), Class (attributes, noMake,
  constructor, ns, coerceFrom, methods, ServiceNamespace()), Function
  (inputs, returnsObject(), returnType), attributes with name/isOptional.
  Excel add-ins: baseName is the last argument; a one-dimensional array comes
  back as a column (so list results are wrapped in TRANSPOSE); several
  outputs come back across a row; an empty cell is NULL for an optional
  argument; object_make(className, baseName, fieldNames, values...).
"""

import argparse
import datetime
import functools
import glob
import json
import math
import os
import sys
import traceback
from collections import OrderedDict

try:
    import spi_replay
except ImportError:
    sys.exit("Cannot import spi_replay for Python %d.%d - run 'make install' in spi/replay/python "
             "(it has to be built for this Python version)" % sys.version_info[:2])
try:
    import spdoc
except ImportError:
    sys.exit("Cannot import spdoc for Python %d.%d - it has to be installed for this Python version"
             % sys.version_info[:2])

from openpyxl import Workbook
from openpyxl.comments import Comment
from openpyxl.styles import Font, PatternFill
from openpyxl.utils import get_column_letter
from openpyxl.worksheet.formula import ArrayFormula


# ---------------------------------------------------------------------------
# Values read from spi_replay Maps
# ---------------------------------------------------------------------------

# spi_replay hands back typed values: a ReplayMap for a Map, a ReplayObjectRef
# for "*N", a ReplayError for an error, a list for an array (a list of lists
# for a matrix), None for a NULL and otherwise the plain Python value.

def is_map(v):
    return isinstance(v, spi_replay.ReplayMap)


def is_ref(v):
    return isinstance(v, spi_replay.ReplayObjectRef)


def is_error(v):
    return isinstance(v, spi_replay.ReplayError)


def is_seq(v):
    return isinstance(v, (list, tuple))


def is_matrix(v):
    return is_seq(v) and len(v) > 0 and is_seq(v[0])


def map_fields(m):
    """The (name, value) pairs of a ReplayMap, in order."""
    return [(name, m.get(name)) for name in m.fieldNames]


class _Missing(object):
    """An argument the log does not show (a field with its default value) -
    nothing between the commas."""
    def __repr__(self):
        return "MISSING"


MISSING = _Missing()


def _is_object(v):
    if is_map(v) and v.className:
        return True
    if is_seq(v) and len(v) > 0 and all(is_map(x) and x.className for x in v):
        return True
    return False


def _has_plain_map(v):
    """A Map without a class can't be passed in a cell."""
    if is_map(v):
        return not v.className or any(_has_plain_map(x) for _, x in map_fields(v))
    if is_seq(v):
        return any(_has_plain_map(x) for x in v)
    return False


def _key(v):
    """What identifies an object: its reference number, else the instance
    (an object that appears inline in a call and is never referred to again)."""
    if is_ref(v) or v.ref:
        return v.ref
    return id(v)


def format_spi_value(v, indent, objects):
    """SPI text for a value - object references are inlined (their full
    content comes from `objects`) since object_from_string can't see cells."""
    pad = " " * indent
    if is_ref(v):
        v = objects[v.ref]
    if is_error(v):
        return "<error: %s>" % v.error
    if is_map(v):
        lines = ["%s {" % v.className]
        for k, x in map_fields(v):
            lines.append("%s %s = %s" % (pad, k, format_spi_value(x, indent + 1, objects)))
        lines.append(pad + "}")
        return "\n".join(lines)
    if is_seq(v):
        matrix = is_matrix(v)
        rows = v if matrix else [v]
        n = sum(len(r) for r in rows)
        dims = "%d,%d" % (len(rows), len(rows[0]) if rows else 0) if matrix else str(n)
        if n == 0:
            return "[%s]" % dims
        lines = ["[%s]" % dims]
        for r in rows:
            lines.append(pad + " {")
            for x in r:
                lines.append(pad + "  " + format_spi_value(x, indent + 2, objects))
            lines.append(pad + " }")
        return "\n".join(lines)
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, str):
        return '"%s"' % v.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
    if isinstance(v, datetime.datetime):
        return v.strftime("%Y-%m-%d %H:%M:%S")
    if isinstance(v, datetime.date):
        return v.strftime("%Y-%m-%d")
    if isinstance(v, float):
        if math.isnan(v):
            return "NAN"
        if math.isinf(v):
            return "INF" if v > 0 else "-INF"
        return repr(v)
    if v is None:
        return "None"
    return str(v)


def object_text_lines(m, objects):
    return ["<spi>"] + format_spi_value(m, 0, objects).splitlines()


def trim_comment(comment, functor):
    """The logger's comment before a call says where it came from (an Excel
    cell like [book.xlsx]Sheet1!C15, or a script file:line), usually followed
    by the function name."""
    c = (comment or "").strip()
    if c.startswith("#"):
        c = c[1:].strip()
    if c.endswith(" " + functor):
        c = c[:-len(functor)].strip()
    return c.rstrip(":").strip()


# ---------------------------------------------------------------------------
# Service descriptions
# ---------------------------------------------------------------------------

class ServiceSet(object):
    """Every .svo in a directory, merged per namespace."""
    def __init__(self, svo_dir):
        files = sorted(glob.glob(os.path.join(svo_dir, "*.svo")))
        if not files:
            sys.exit("No .svo files found in %s" % svo_dir)
        groups = OrderedDict()
        for path in files:
            svc = spdoc.Service.from_file(path)
            groups.setdefault(svc.ns, []).append((path, svc))
        self.by_ns = OrderedDict()
        self.info = []
        self._warned = set()
        self.unknown_classes = set()    # classes no service description knows
        self._classes = {}              # namespace -> {name in the log: class name}
        for ns, group in groups.items():
            base = [s for _, s in group if not s.sharedService]
            shared = [s for _, s in group if s.sharedService]
            if len(base) != 1:
                sys.stderr.write("Warning: namespace %s has %d services that are not shared (expected "
                                 "one) - ignored\n" % (ns, len(base)))
                continue
            merged = base[0].CombineSharedServices(shared) if shared else base[0]
            self.by_ns[ns] = merged
            # instances are serialised under the class's ObjectName() (its objectName, else its name)
            names = {}
            for cname in merged.getClasses():
                names[cname] = cname
                cls = merged.getClass(cname)
                logged = cls.ObjectName()           # objectName if the class has one, else its name
                if logged and isinstance(logged, str):
                    names[logged] = cname
            self._classes[ns] = names
            self.info.append("%s: %s %s (%d file(s))" % (ns, base[0].name, base[0].version, len(group)))

    def only_namespace(self):
        return next(iter(self.by_ns)) if len(self.by_ns) == 1 else None

    def find_function(self, functor):
        """The spdoc Function for a logged name like clib.DateListMerge."""
        ns, _, rest = functor.partition(".")
        svc = self.by_ns.get(ns)
        if svc is None or not rest:
            return None
        try:
            fn = svc.getConstruct(rest)
        except Exception:
            fn = None
        if isinstance(fn, (spdoc.Function, spdoc.Class)):
            return fn                               # a Class: its implied constructor, clib.CashSwapCurve
        fn = self._find_method(svc, rest)           # clib.CashSwapCurve.ZeroCurve
        if fn is None and functor not in self._warned:
            # something has gone wrong
            self._warned.add(functor)
            sys.stderr.write("Warning: %s is not a Function, class constructor or class method in "
                             "the service description\n" % functor)
        return fn

    @staticmethod
    def _find_method(svc, rest):
        """The spdoc Function of a class method logged as Class.method."""
        cname, _, mname = rest.rpartition(".")
        if not cname:
            return None
        try:
            cls = svc.getClass(cname)
        except Exception:
            return None
        for m in cls.methods:
            if m.function.name == mname:
                return m.function
        return None

    def find_class(self, class_name):
        for ns, svc in self.by_ns.items():
            if class_name in self._classes[ns]:
                return svc.getClass(self._classes[ns][class_name])
        self.unknown_classes.add(class_name)
        return None


# ---------------------------------------------------------------------------
# Workbook
# ---------------------------------------------------------------------------

HEADER_FILL = PatternFill("solid", fgColor="1F3864")
OBJECT_FILL = PatternFill("solid", fgColor="385723")
INPUT_FILL = PatternFill("solid", fgColor="FFF2CC")
RESULT_FILL = PatternFill("solid", fgColor="E2EFDA")
REQUIRED_FILL = PatternFill("solid", fgColor="F8CBAD")
LOGGED_FONT = Font(color="7F7F7F")
WHITE_BOLD = Font(bold=True, color="FFFFFF")
LABEL_FONT = Font(color="595959")

# Every action is a block: a header row (step number and function), a row for
# each argument (label in column B, value(s) from column C), the result (label
# "result", formula in column D) and, with --with-checks, the logged output and
# the check.
COL_STEP, COL_LABEL, COL_INPUT, COL_RESULT = 1, 2, 3, 4


class ExcelNames(object):
    """How the Excel build names its functions, from the options JSON it
    wrote (only the keys used here; any other key is ignored)."""
    DEFAULTS = {"funcNameSep": ".", "nameAtEnd": True, "upperCase": False, "nsUpperCase": False,
                "noObjectFuncs": False, "noPrefixObjectFuncs": False,
                "objectMake": "object_make", "objectFromString": "object_from_string",
                "objectToString": "object_to_string"}

    def __init__(self, path=None):
        self.opt = dict(self.DEFAULTS)
        if path:
            with open(path) as f:
                given = json.load(f)
            self.opt.update((k, v) for k, v in given.items() if k in self.DEFAULTS)
        self.sep = self.opt["funcNameSep"]
        self.name_at_end = bool(self.opt["nameAtEnd"])

    def ns(self, ns):
        return ns.upper() if self.opt["nsUpperCase"] else ns

    def join(self, ns, *parts):
        """ns, then names that are already in their final case."""
        return self.sep.join(p for p in (self.ns(ns),) + parts if p)

    def function(self, functor, is_class=False):
        """The Excel name of a logged function ('ns.name', or 'ns.Class.method'
        for a method). A class and a method name are never converted to upper
        case; a plain function name is when upperCase is set."""
        ns, dot, rest = functor.partition(".")
        if not dot:
            return functor
        if "." in rest:
            return self.join(ns, *rest.split("."))
        return self.join(ns, rest.upper() if self.opt["upperCase"] and not is_class else rest)

    def object_func(self, ns, key):
        """objectMake etc: prefixed with the namespace unless the object
        functions are implemented elsewhere or are not prefixed."""
        name = self.opt[key]
        if self.opt["noObjectFuncs"] or self.opt["noPrefixObjectFuncs"] or not ns:
            return name
        return self.join(ns, name)


class NameSet(object):
    """The ExcelNames for each namespace, from NAMESPACE-xlo.json in xlo_dir
    (defaults for a namespace with no such file)."""
    def __init__(self, xlo_dir):
        self.xlo_dir = xlo_dir
        self.by_ns = {}
        self.info = []

    def get(self, ns):
        if not ns:                      # unknown namespace: the defaults, said once where it arises
            ns = ""
            self.by_ns.setdefault(ns, ExcelNames())
        if ns not in self.by_ns:
            path = os.path.join(self.xlo_dir, "%s-xlo.json" % ns) if ns else None
            if path and os.path.isfile(path):
                self.by_ns[ns] = ExcelNames(path)
                self.info.append("%s: options from %s" % (ns, path))
            else:
                self.by_ns[ns] = ExcelNames()
                self.info.append("%s: no %s-xlo.json in %s - default options" % (ns, ns, self.xlo_dir))
                sys.stderr.write("Warning: no %s-xlo.json in %s - using the default options for %s\n"
                                 % (ns, self.xlo_dir, ns))
        return self.by_ns[ns]


class Step(object):
    """One row of the workbook: a logged call or an object to be created.
    inputs is a list of (name, value) in the order the Excel function takes
    them; base is the baseName argument (plain text) or None, placed last, or
    second when base_pos is 1."""
    def __init__(self, functor, inputs, kind, returns_object=False, output=None,
                 has_output=False, source="", base=None, base_pos=-1, required=()):
        self.functor = functor
        self.inputs = inputs
        self.kind = kind
        self.returns_object = returns_object
        self.output = output
        self.has_output = has_output
        self.source = source
        self.base = base
        self.base_pos = base_pos
        self.required = set(required)
        self.header_row = 0
        self.handle_cell = None
        self.output_names = None        # the names, when the call has several outputs (not an array)


def _text_cells(lines, limit=32000):
    """Object text as few cells as possible - one normally, more only past
    Excel's 32767-character cell limit (split on line boundaries)."""
    cells, cur = [], []
    for line in lines:
        if cur and sum(len(x) + 1 for x in cur) + len(line) > limit:
            cells.append("\n".join(cur))
            cur = []
        cur.append(line)
    cells.append("\n".join(cur))
    return cells if len(cells) > 1 else cells[0]


def _excel_scalar(v):
    if is_ref(v):
        return "*%d" % v.ref                # an object the log only refers to
    if is_error(v):
        return "#ERROR: " + v.error
    if is_map(v):
        return "%s *%d" % (v.className, v.ref) if v.ref > 0 else v.className
    if isinstance(v, float) and (math.isnan(v) or math.isinf(v)):
        return format_spi_value(v, 0, {})
    return v


def _format_like(c, v):
    if isinstance(v, datetime.datetime):
        c.number_format = "yyyy-mm-dd hh:mm:ss"
    elif isinstance(v, datetime.date):
        c.number_format = "yyyy-mm-dd"


def _set(ws, row, col, v):
    c = ws.cell(row, col, _excel_scalar(v))
    _format_like(c, v)
    return c


def _addr(row, col, absolute=True):
    d = "$" if absolute else ""
    return "%s%s%s%d" % (d, get_column_letter(col), d, row)


def _range(row, col, nrows, ncols):
    if nrows <= 1 and ncols <= 1:
        return _addr(row, col, False)
    return "%s:%s" % (_addr(row, col, False), _addr(row + nrows - 1, col + ncols - 1, False))


def _shape(v):
    """(rows, cols) a value occupies: vectors run across, matrices across/down."""
    if is_matrix(v):
        return len(v), max([len(r) for r in v] + [1])
    if is_seq(v):
        return 1, max(len(v), 1)
    return 1, 1


def _item(v, i, j):
    if is_matrix(v):
        r = v[i] if i < len(v) else []
        return r[j] if j < len(r) else None
    if is_seq(v):
        return v[j] if j < len(v) else None
    return v


class Sheet(object):
    """The workbook, written one block at a time as the actions arrive."""
    def __init__(self, options, logfile):
        self.options = options
        self.logfile = logfile
        self.checks = options.with_checks
        self.max_col = max(COL_INPUT, COL_RESULT)
        self.cell_of_key = {}           # object ref (or id) -> its handle cell
        self.steps = []
        self.check_cells = []
        self.unresolved = []

        self.wb = Workbook()
        self.summary = self.wb.active
        self.summary.title = "Summary"
        self.ws = self.wb.create_sheet(options.sheet_name)
        self.ws.cell(1, 1, "Replay of %s" % os.path.basename(logfile)).font = Font(bold=True, size=13)
        self.row = 3

    def add(self, step):
        self.row, check = self._write_step(self.ws, self.row, len(self.steps) + 1, step)
        self.steps.append(step)
        self.check_cells.append(check)

    def _handle(self, v):
        cell = self.cell_of_key.get(_key(v))
        if cell is None and _key(v) not in self.unresolved:
            self.unresolved.append(_key(v))
        return cell

    def _cell_for_value(self, ws, row, col, v):
        """Writes one input value; object references become a formula
        pointing at the producing step's handle cell."""
        if is_ref(v) or (is_map(v) and v.className and (v.ref or id(v) in self.cell_of_key)):
            cell = self._handle(v)
            if cell is None:
                c = ws.cell(row, col, "#UNRESOLVED *%d" % v.ref)
            else:
                c = ws.cell(row, col, "=" + _addr(*cell))
                c.font = Font(color="1F4E78")
        else:
            c = _set(ws, row, col, v)
        c.fill = INPUT_FILL
        return c

    def _write_step(self, ws, row, n, step):
        head = row
        step.header_row = head
        ws.cell(head, COL_STEP, n)
        ws.cell(head, COL_LABEL, step.functor)

        # the arguments, one labelled row each, in the order the Excel function
        # takes them (the baseName is one of them)
        items = list(step.inputs)
        if step.base is not None:
            items.insert(len(items) if step.base_pos < 0 else step.base_pos, ("baseName", step.base))
        args, r, right = [], head + 1, max(COL_INPUT, COL_RESULT)
        for name, v in items:
            if v is MISSING:
                args.append("")                 # nothing between the commas
                continue
            if is_seq(v) and len(v) == 1 and (is_ref(v[0]) or (is_map(v[0]) and v[0].className)):
                v = v[0]                        # a single object in a one-element array
            if is_seq(v) and len(v) == 0:
                # an empty array is nothing passed: arrays are always optional, and a
                # blank cell would be an array with one undefined element
                ws.cell(r, COL_LABEL, name).font = LABEL_FONT
                ws.cell(r, COL_INPUT).fill = INPUT_FILL
                args.append("")
                r += 1
                continue
            nrows, ncols = _shape(v)
            ws.cell(r, COL_LABEL, name).font = LABEL_FONT
            for i in range(nrows):
                for j in range(ncols):
                    x = _item(v, i, j)
                    if is_seq(v) and x is None:
                        ws.cell(r + i, COL_INPUT + j).fill = INPUT_FILL   # empty array
                    else:
                        self._cell_for_value(ws, r + i, COL_INPUT + j, x)
            if v is None and name in step.required:
                c = ws.cell(r, COL_INPUT)
                c.fill = REQUIRED_FILL
                c.comment = Comment("%s is required but the log has NULL" % name,
                                    "spi_log_to_excel", width=200, height=40)
            args.append(_range(r, COL_INPUT, nrows, ncols))
            r += nrows
            right = max(right, COL_INPUT + ncols - 1)

        # the result: a list or matrix gets its own row(s), like the inputs
        out = step.output
        if step.output_names:
            # several named outputs: one row each, whatever their shape (a list
            # runs across the row); the add-in returns them as columns, so the
            # formula is transposed
            out = [x if is_seq(x) else [x] for x in out]
            onrows, oncols = _shape(out)
        elif step.returns_object or not is_seq(out):
            onrows, oncols = 1, 1
        else:
            onrows, oncols = _shape(out)
        res_row = r
        ws.cell(res_row, COL_LABEL, "result").font = LABEL_FONT
        if step.output_names:               # each output named, in the inputs' column
            for i, name in enumerate(step.output_names):
                ws.cell(res_row + i, COL_INPUT, name).font = LABEL_FONT
        res_rng = _range(res_row, COL_RESULT, onrows, oncols)
        while args and args[-1] == "":
            args.pop()                          # trailing arguments left out
        formula = "=%s(%s)" % (step.functor, ",".join(args))
        if step.output_names or (is_seq(out) and not is_matrix(out) and not step.returns_object
                                 and oncols > 1):
            # the add-in returns a one-dimensional array as a column, and over
            # a row Excel would repeat its first element: transpose it
            formula = "=TRANSPOSE(%s)" % formula[1:]
        if onrows > 1 or oncols > 1:
            ws.cell(res_row, COL_RESULT).value = ArrayFormula(res_rng, formula)
        else:
            ws.cell(res_row, COL_RESULT).value = formula
        for i in range(onrows):
            for j in range(oncols):
                c = ws.cell(res_row + i, COL_RESULT + j)
                c.fill = RESULT_FILL
                c.font = Font(bold=True)
                _format_like(c, _item(out, i, j))
        step.handle_cell = (res_row, COL_RESULT)
        if is_ref(out) or (is_map(out) and out.className):
            self.cell_of_key.setdefault(_key(out), step.handle_cell)
        right = max(right, COL_RESULT + oncols - 1)
        r = res_row + onrows

        # with --with-checks: the logged output and the check against it
        check = None
        if self.checks and step.has_output:
            is_array = onrows * oncols > 1
            ws.cell(r, COL_LABEL, "logged output").font = LABEL_FONT
            if step.output_names:
                for i, name in enumerate(step.output_names):
                    ws.cell(r + i, COL_INPUT, name).font = LABEL_FONT
            for i in range(onrows):
                for j in range(oncols):
                    if step.output_names and j >= len(out[i]):
                        continue                    # past the end of that output
                    if not is_array and is_seq(out) and not out:
                        continue                    # an empty array: nothing to show
                    c = _set(ws, r + i, COL_RESULT + j, _item(out, i, j) if is_array else out)
                    c.font = LOGGED_FONT
            log_rng = _range(r, COL_RESULT, onrows, oncols)
            log_row = r
            r += onrows
            if step.output_names:
                # the outputs need not be arrays, or have the same length, so
                # each is checked over its own length and then combined
                first = r
                for i, name in enumerate(step.output_names):
                    x = step.output[i]
                    if is_seq(x) and len(x) == 1:
                        x = x[0]
                    n_i = max(len(x), 1) if is_seq(x) else 1
                    if i == 0:
                        ws.cell(r, COL_LABEL, "check").font = LABEL_FONT
                    ws.cell(r, COL_INPUT, name).font = LABEL_FONT
                    self._write_check(ws.cell(r, COL_RESULT), step,
                                      _range(res_row + i, COL_RESULT, 1, n_i),
                                      _range(log_row + i, COL_RESULT, 1, n_i), n_i > 1, x)
                    r += 1
                rng = _range(first, COL_RESULT, r - first, 1)
                ws.cell(r, COL_INPUT, "all").font = LABEL_FONT
                c = ws.cell(r, COL_RESULT)
                c.value = ('=IF(COUNTIF(%s,"OK*")=ROWS(%s),"OK",IF(COUNTIF(%s,"ERROR")>0,"ERROR","DIFF"))'
                           % (rng, rng, rng))
                c.font = Font(bold=True)
            else:
                ws.cell(r, COL_LABEL, "check").font = LABEL_FONT
                self._write_check(ws.cell(r, COL_RESULT), step, res_rng, log_rng, is_array, out)
            check = (r, COL_RESULT)
            r += 1

        # the header band, as wide as the block
        fill = HEADER_FILL if step.kind == "call" else OBJECT_FILL
        for c in range(1, right + 1):
            hc = ws.cell(head, c)
            hc.fill = fill
            hc.font = WHITE_BOLD
        self.max_col = max(self.max_col, right)
        return r + 1, check                     # a blank row between blocks

    def _write_check(self, c, step, res, log, is_array, out):
        tol = self.options.tolerance
        if is_error(out):
            c.value = '=IF(ISERROR(%s),"OK (error expected)","DIFF - logged an error")' % res
        elif is_seq(out) and not out:
            # the log has an empty array: the result should be empty (an error is reported as one)
            c.value = '=IF(ISERROR(%s),"ERROR",IF(%s="","OK","DIFF"))' % (res, res)
        elif step.returns_object and out is None:
            # the log has NULL: the result should be empty
            c.value = '=IF(ISERROR(%s),"ERROR",IF(%s="","OK","DIFF"))' % (res, res)
        elif step.returns_object:
            c.value = '=IF(ISERROR(%s),"ERROR",IF(%s="","ERROR","OK"))' % (res, res)
        elif is_array:
            f = ('=IFERROR(IF(SUMPRODUCT(--ISNUMBER(%(l)s))=ROWS(%(l)s)*COLUMNS(%(l)s),'
                 'IF(MAX(ABS(%(r)s-%(l)s))<=%(t)s*MAX(1,MAX(ABS(%(l)s))),"OK","DIFF"),'
                 'IF(AND(%(r)s=%(l)s),"OK","DIFF")),"ERROR")') % {"r": res, "l": log, "t": tol}
            c.value = ArrayFormula(_addr(c.row, c.column, False), f)
        elif isinstance(out, (int, float, datetime.date)) and not isinstance(out, bool):
            c.value = ('=IFERROR(IF(ABS(%s-%s)<=%s*MAX(1,ABS(%s)),"OK","DIFF"),"ERROR")'
                       % (res, log, tol, log))
        else:
            c.value = '=IFERROR(IF(%s=%s,"OK","DIFF"),"ERROR")' % (res, log)
        c.font = Font(bold=True)

    def save(self, out_path, info_lines):
        ws = self.ws
        for col, w in zip(range(1, 5), (6, 22, 18, 18)):       # step, label, inputs and results
            ws.column_dimensions[get_column_letter(col)].width = w
        for col in range(5, self.max_col + 1):
            ws.column_dimensions[get_column_letter(col)].width = 14
        # keep the step number and labels in view while scrolling across
        ws.freeze_panes = ws.cell(3, 3)
        self._write_summary(self.summary, info_lines)
        self.wb.save(out_path)

    def _write_summary(self, ws, info_lines):
        ws["A1"] = "SPI log replay"
        ws["A1"].font = Font(bold=True, size=14)
        ws["A2"] = ("Generated %s from %s. Every logged call is repeated as a formula on the '%s' "
                    "sheet. Load the add-in(s) first, then recalculate (Ctrl+Alt+F9) - SPI add-ins "
                    "usually switch Excel to manual calculation."
                    % (datetime.date.today().isoformat(), os.path.abspath(self.logfile), self.options.sheet_name))
        ws["A2"].font = Font(italic=True, color="595959")
        r = 3
        for line in info_lines:
            ws.cell(r, 1, line).font = Font(color="595959")
            r += 1
        if self.unresolved:
            ws.cell(r, 1, "Objects used but never defined in the log: %s" %
                    ", ".join("*%d" % k for k in self.unresolved)).font = Font(bold=True, color="C00000")
            r += 1
        top = r + 1
        heads = ["#", "Function", "Kind", "Last comment (location of call)"] + (["Status"] if self.checks else [])
        for i, h in enumerate(heads, 1):
            c = ws.cell(top, i, h)
            c.font = Font(bold=True, color="FFFFFF")
            c.fill = HEADER_FILL
        sheet = "'%s'" % self.options.sheet_name
        for n, (step, check) in enumerate(zip(self.steps, self.check_cells), 1):
            row = top + n
            ws.cell(row, 1, n)
            link = ws.cell(row, 2, step.functor)
            link.hyperlink = "#%s!A%d" % (sheet, step.header_row)
            link.font = Font(color="0563C1", underline="single")
            ws.cell(row, 3, step.kind)
            ws.cell(row, 4, step.source)
            if not self.checks:
                continue
            if check:
                ws.cell(row, 5, "=%s!%s" % (sheet, _addr(*check)))
            else:
                ws.cell(row, 5, "(no logged output)")
        if self.checks:
            first, last = top + 1, top + len(self.steps)
            ws.cell(last + 2, 1, "Totals").font = Font(bold=True)
            ws.cell(last + 2, 2, '=COUNTIF(E%d:E%d,"OK*")&" OK, "&COUNTIF(E%d:E%d,"DIFF*")&" DIFF, "'
                                 '&COUNTIF(E%d:E%d,"ERROR")&" ERROR"' % ((first, last) * 3))
        for col, w in zip("ABCDE", (5, 52, 20, 60, 22)):
            ws.column_dimensions[col].width = w
        ws.freeze_panes = ws.cell(top + 1, 1)


# ---------------------------------------------------------------------------
# Actions -> rows
# ---------------------------------------------------------------------------
def _traced(fn):
    """spi_replay reports an exception in a callback without a Python
    traceback - print it, with the call being processed."""
    @functools.wraps(fn)
    def wrapper(self, action):
        try:
            return fn(self, action)
        except Exception:
            try:
                what = action.inputs.className
            except Exception:
                what = "?"
            sys.stderr.write("\nError while processing %s:\n" % what)
            traceback.print_exc()
            raise
    return wrapper


class ExcelGenerator(spi_replay.ReplayCodeGenerator):
    """Receives the actions in the order spi_replay determines they
    must happen, and turns them into Steps."""

    def __init__(self, sheet, services, options):
        self.sheet = sheet
        self.services = services
        self.options = options
        self.objects = {}
        self.default_ns = services.only_namespace()   # for a class no service knows
        self.unknown_ns_warned = set()
        self.nameset = options.nameset

    @_traced
    def GenerateFunction(self, action):
        inputs = action.inputs
        functor = inputs.className
        if "." in functor and self.default_ns is None:
            self.default_ns = functor.partition(".")[0]
        fn = self.services.find_function(functor)
        names = self.nameset.get(functor.partition(".")[0] if "." in functor else self.default_ns)
        excel_name = names.function(functor, isinstance(fn, spdoc.Class))
        fields = OrderedDict((k, self._simplify(v)) for k, v in map_fields(inputs))
        self._ensure_values(fields.values())

        out_map = action.output
        out_value, out_names = None, None
        if out_map is not None:
            out_fields = map_fields(out_map)
            outs = [v for _, v in out_fields]
            out_value = outs[0] if len(outs) == 1 else outs
            if len(outs) > 1:
                out_names = [k for k, _ in out_fields]      # several outputs, not an array
        is_class = isinstance(fn, spdoc.Class)      # the class's own constructor function
        if fn is None:
            returns_object = _is_object(out_value)
        else:
            returns_object = True if is_class else fn.returnsObject()

        base = None
        if returns_object:
            if is_map(out_value) and out_value.className:
                name = out_value.className
            elif is_seq(out_value) and out_value and is_map(out_value[0]):
                name = out_value[0].className
            else:
                name = self._return_type_name(fn) or functor
            base = name.split(".")[-1]

        required = ()
        if fn is not None:
            optional = dict((a.name, a.isOptional) for a in (fn.attributes if is_class else fn.inputs))
            required = [k for k, v in fields.items() if v is None and optional.get(k) is False]

        source = trim_comment(getattr(action, "comment", ""), functor)
        step = Step(excel_name, list(fields.items()), "call", returns_object, out_value,
                    out_map is not None, source, base, base_pos=-1 if names.name_at_end else 0, required=required)
        step.output_names = out_names
        self.sheet.add(step)

    @staticmethod
    def _return_type_name(fn):
        try:
            return fn.name if isinstance(fn, spdoc.Class) else fn.returnType.name
        except Exception:
            return None

    @_traced
    def GenerateObject(self, action):
        m = action.inputs
        self._make_object(m)

    _PLAIN_TYPES = {"STRING": str, "CHAR": str, "INT": int, "DOUBLE": (int, float), "BOOL": bool,
                    "DATE": datetime.date, "DATETIME": datetime.datetime}

    def _simplify(self, v):
        """An object that is only there to be coerced from a plain value
        (DateInterval { name = "6M" }, never referred to again) is entered as
        that value - Excel makes the object itself. Only with --coerce."""
        if not self.options.coerce:
            return v
        if is_seq(v):
            return [self._simplify(x) for x in v]
        if is_map(v) and v.className and not v.ref:
            cls = self.services.find_class(v.className)
            public = [(k, x) for k, x in map_fields(v) if not k.startswith("_")]
            if cls is not None and len(public) == 1:
                k, x = public[0]
                for c in cls.coerceFrom:
                    a = c.coerceFrom
                    expected = self._PLAIN_TYPES.get(str(a.dataType.publicType).split(".")[-1])
                    if a.name == k and not (is_map(x) or is_seq(x) or is_ref(x)) and \
                            (expected is None or isinstance(x, expected)):
                        return x
        return v

    def _ensure_values(self, values):
        """Objects the log shows inline (never made by an earlier action) are
        created first; a reference to an unknown object is reported."""
        for v in values:
            if is_seq(v):
                self._ensure_values(v)
            elif is_ref(v):
                if _key(v) not in self.sheet.cell_of_key:
                    self.sheet._handle(v)           # records it as unresolved
            elif is_map(v) and v.className:
                self._make_object(v)

    def _make_object(self, m):
        if _key(m) in self.sheet.cell_of_key:
            return                                  # an earlier call produced it
        simple = OrderedDict((k, self._simplify(v)) for k, v in map_fields(m))
        self._ensure_values(simple.values())
        if m.ref:
            self.objects[m.ref] = m
        cls_name = m.className
        cls = self.services.find_class(cls_name)
        ns = cls.ServiceNamespace() if cls is not None else (self.default_ns or "")
        if not ns and cls_name not in self.unknown_ns_warned:
            self.unknown_ns_warned.add(cls_name)
            sys.stderr.write("Warning: class %s has no service description and the namespace of the "
                             "log is not known - using the default options and no namespace prefix "
                             "for it\n" % cls_name)
        names = self.nameset.get(ns)
        base_pos = -1 if names.name_at_end else 0
        public = [(k, v) for k, v in simple.items() if not k.startswith("_")]
        plain = any(_has_plain_map(v) for _, v in public)
        base = cls_name.split(".")[-1]

        attrs = list(cls.attributes) if cls is not None else []
        if (cls is not None and not cls.noMake and not plain and
                all(k in set(a.name for a in attrs) for k, _ in public)):
            # the class's own constructor; fields the log doesn't show are
            # empty (their default) and trailing ones are left off
            if cls.constructor:
                fname = names.join(ns, cls.ns, cls.constructor)
            else:
                fname = names.join(ns, cls.name)        # not the objectName the log uses
            # an empty vector is left out like a field the log doesn't show: in a cell
            # it would be a vector with one undefined element
            values = dict((k, v) for k, v in public if not (is_seq(v) and len(v) == 0))
            inputs = [(a.name, values.get(a.name, MISSING)) for a in attrs]
            while inputs and inputs[-1][1] is MISSING:
                inputs.pop()
            step = Step(fname, inputs, "object", True, m, True, "", base, base_pos=base_pos)
        elif not plain:
            fname = names.object_func(ns, "objectMake")
            public = [(k, v) for k, v in public if not (is_seq(v) and len(v) == 0)]   # see above
            fields = [k for k, _ in public]
            inputs = [("class name", cls_name), ("field names", fields)] + public
            step = Step(fname, inputs, "object (make)", True, m, True, "", base, base_pos=1)
        else:
            fname = names.object_func(ns, "objectFromString")
            inputs = [("object text", _text_cells(object_text_lines(m, self.objects)))]
            step = Step(fname, inputs, "object (from string)", True, m, True, "", base, base_pos=1)
        self.sheet.add(step)

# ---------------------------------------------------------------------------

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("logfile")
    ap.add_argument("--wait", "-w", action="store_true", help="wait for a keypress before exiting")
    ap.add_argument("-o", "--output", help="output .xlsx (default: LOGFILE with .xlsx extension)")
    ap.add_argument("--output-dir", metavar="DIR",
                    help="put the workbook, named after the log file, in this directory "
                         "(default: the directory of the log file; -o overrides it)")
    ap.add_argument("--svo-dir", required=True,
                    help="directory holding the service descriptions (*.svo)")
    ap.add_argument("--open", action="store_true", help="open the workbook when it has been written")
    ap.add_argument("--xlo-dir", metavar="DIR",
                    help="directory holding NAMESPACE-xlo.json, the options the Excel build was "
                         "generated with (default: the --svo-dir)")
    ap.add_argument("--coerce", action="store_true",
                    help="enter an object with a single field that its class can be coerced from "
                         "(DateInterval {name = \"6M\"}) as that plain value, leaving Excel to coerce "
                         "it, instead of building the object")
    ap.add_argument("--results-left", action="store_true",
                    help="results in column C and inputs in column D (default: inputs in C, results in D)")
    ap.add_argument("--with-checks", action="store_true",
                    help="also show each call's logged output and an OK/DIFF/ERROR check of the "
                         "recalculated result against it (a regression test of the log)")
    ap.add_argument("--tolerance", default="1e-9", help="relative tolerance for --with-checks")
    ap.add_argument("--sheet-name", default="Replay")
    options = ap.parse_args(argv)

    if options.results_left:
        global COL_INPUT, COL_RESULT
        COL_INPUT, COL_RESULT = 4, 3

    if options.wait:
        input("Press enter to continue:")

    options.nameset = NameSet(options.xlo_dir or options.svo_dir)
    services = ServiceSet(options.svo_dir)
    log = spi_replay.ReplayLog.Read(options.logfile)

    sheet = Sheet(options, options.logfile)
    generator = ExcelGenerator(sheet, services, options)

    if generator.default_ns is None:
        # several namespaces: an object of a class no service describes, logged
        # before any call, would otherwise have none - use the first call's
        try:
            for a in log.actions:
                name = getattr(getattr(a, "inputs", None), "className", "")
                if isinstance(a, spi_replay.ReplayFunctionAction) and "." in name:
                    generator.default_ns = name.partition(".")[0]
                    break
        except Exception:
            pass

    log.generateCode(generator)

    info = ["Services in the log: %s" % ", ".join(log.serviceNames),
            "Service descriptions from %s:" % os.path.abspath(options.svo_dir)]
    info += ["    " + line for line in services.info]
    info += ["Excel generator options:"] + ["    " + line for line in options.nameset.info]
    if options.output:
        out = options.output
    else:
        out = os.path.splitext(os.path.basename(options.logfile))[0] + ".xlsx"
        out = os.path.join(options.output_dir or os.path.dirname(options.logfile), out)
    if os.path.dirname(out) and not os.path.isdir(os.path.dirname(out)):
        os.makedirs(os.path.dirname(out))
    sheet.save(out, info)
    n_calls = sum(1 for s in sheet.steps if s.kind == "call")
    print("Wrote %s: %d logged calls, %d objects recreated" % (out, n_calls, len(sheet.steps) - n_calls))
    if services.unknown_classes:
        print("Note: no service description for class(es) %s - made with object_make from their "
              "logged fields" % ", ".join(sorted(services.unknown_classes)))
    if sheet.unresolved:
        print("Warning: %d object(s) used but never defined in the log" % len(sheet.unresolved))
    if options.open:
        if hasattr(os, "startfile"):
            os.startfile(out)               # the same as double-clicking it
        else:
            print("--open only works on Windows")


if __name__ == "__main__":
    main()
