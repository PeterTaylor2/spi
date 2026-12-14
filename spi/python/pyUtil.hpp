/*

    Sartorial Programming Interface (SPI) runtime libraries
    Copyright (C) 2012-2023 Sartorial Programming Ltd.

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301
    USA

*/
/*
***************************************************************************
** pyUtil.hpp
**
** General purpose Python utility functions.
**
** Note that all functions are in the spi namespace, but also use the
** prefix py (lower case). This is to distinguish them from the Python
** C-interface which uses the prefix Py (mixed case). Otherwise there
** might be name clashes which would require us to use :: before functions
** from the Python C-interface.
***************************************************************************
*/

#ifndef SPI_PYUTIL_HPP
#define SPI_PYUTIL_HPP

#include "DeclSpec.h"
#include <Python.h>

inline void intrusive_ptr_add_ref(PyObject* p);
inline void intrusive_ptr_release(PyObject* p);

#include <spi/RefCounter.hpp>
#include <spi/Object.hpp>

typedef spi_boost::intrusive_ptr<PyObject> PyObjectSP;

inline void intrusive_ptr_add_ref(PyObject* p)
{
    Py_XINCREF(p);
}

inline void intrusive_ptr_release(PyObject* p)
{
    Py_XDECREF(p);
}

SPI_BEGIN_NAMESPACE

/**
 * Wraps a PyObject* in a PyObjectSP.
 *
 * add_ref = false (the default): the PyObjectSP adopts a *new* reference,
 * i.e. the result of a Python C API call that hands you a reference you own
 * (PyObject_GetAttr, PySequence_GetItem, PyNumber_Float, PySequence_Fast
 * etc). The reference count is not incremented, and the PyObjectSP does the
 * Py_DECREF when the last copy goes out of scope. This is the common case,
 * which is why the default differs from a normal intrusive_ptr.
 *
 * add_ref = true: use this for a *borrowed* reference (PyList_GetItem,
 * PyTuple_GetItem, PySequence_Fast_GET_ITEM etc, or a PyObject* that you
 * were passed), so that the PyObjectSP gets a reference of its own.
 *
 * Returns an empty PyObjectSP if pyo is NULL. For a Python API call that
 * normally means an exception is set, so the caller should check and throw
 * PyException.
 *
 * Do not construct a PyObjectSP directly from a raw pointer: the
 * intrusive_ptr constructor defaults to add_ref = true, which leaks a
 * reference when applied to a new reference.
 *
 * To return the object to Python as a PyObject* use pyoRelease.
 */
SPI_PY_IMPORT
PyObjectSP pyoShare(PyObject* pyo, bool add_ref = false);

/**
 * Returns the underlying PyObject* as a *new* reference: the reference count
 * is incremented and the caller owns that extra reference. Use it to return
 * the object to Python, or to pass it to an API that steals a reference
 * (PyTuple_SetItem, PyList_SetItem).
 *
 * The PyObjectSP keeps its own reference and drops it as normal when it goes
 * out of scope, so the caller's reference is what keeps the object alive.
 *
 * Returns NULL (incrementing nothing) if the PyObjectSP is empty.
 *
 * See also pyoShare.
 */
PyObject* pyoRelease(const PyObjectSP& pyo);

/**
 * When a C++ exception is detected, call this function to exit the
 * function at the top-level of the Python/C++ interface. For usage see
 * also PyException class.
 */
SPI_PY_IMPORT
PyObject* pyExceptionHandler(const char* msg);

/**
 * When a Python exception is detected, call this function to raise
 * a C++ exception.
 */
SPI_PY_IMPORT
void pyPythonExceptionHandler();

/**
 * C++ exception class that we can throw at a low-level after we have set
 * a Python error. You should only catch this at the highest level.
 * Note that this exception class is not a sub-class of std::exception.
 *
 * Thus the standard block for the highest level Python/C++ functions is
 * as follows:
 *
 * try
 * {
 *     code;
 *     return pyo;
 * }
 * catch (spi::PyException)  { return NULL; }
 * catch (std::exception &e) { return spi::pyExceptionHandler(e.what()); }
 */
class SPI_PY_IMPORT PyException
{};

/**
 * Converts a tuple object to a vector of objects.
 *
 * The outputs remain owned by the tuple, and hence you should not increment
 * or decrement the reference count of the outputs.
 *
 * If the input is not a tuple, then returns a vector of size one containing
 * the input value.
 */
std::vector<PyObject*> pyTupleToVector(PyObject* in);

/**
 * Converts a C-style array of args to a vector of objects.
 *
 * The outputs remain owned by the input array, and hence you should not increment
 * or decrement the reference count of the outputs.
 */
std::vector<PyObject*> pyArrayToVector(PyObject* const* in, Py_ssize_t nargs);

/**
 * Class which obtains the interpreter lock and releases it when you go out of
 * scope.
 *
 * Needed in particular in the context of Python delegate classes where the Python
 * code is invoked by C++ code which might not be in the main thread of a Python
 * process.
 */
class SPI_PY_IMPORT PyInterpreterLock
{
public:
    PyInterpreterLock();
    ~PyInterpreterLock();

private:
    PyGILState_STATE gstate;
};

void SPI_PY_IMPORT pyGetCaller(
    std::string* filename,
    int* lineno);

SPI_END_NAMESPACE

#endif
