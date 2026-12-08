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
** pyInput.cpp
**
** Functions for converting from PyObject to C++ data types.
***************************************************************************
*/

#include "../pyInput.hpp"

#include "../pyUtil.hpp"
#include "../pyDate.hpp"
#include "../pyObject.hpp"

#include <spi_util/Utils.hpp>
#include <spi/RuntimeError.hpp>

#include "pyVersion.hpp"

SPI_BEGIN_NAMESPACE

using spi_util::IntegerCast;

namespace {

    /**
     * Converts from PyObject to vector, applying toScalar to each element.
     *
     * PySequence_Fast always returns a list or a tuple, so the elements are
     * fetched as borrowed references in both builds:
     *   - full API:    PySequence_Fast_GET_ITEM (macro, borrowed)
     *   - limited API: PyList_GetItem / PyTuple_GetItem (stable ABI, borrowed)
     *
     * Do NOT use PySequence_GetItem here - it returns a new reference, which
     * leaked one reference per element in the previous limited-API code.
     */
    template <typename T, typename F>
    std::vector<T> pyoToVectorImpl(PyObject* pyo, F toScalar)
    {
        PyObjectSP pyoArray = pyoShare(
            PySequence_Fast(pyo, "Not a sequence"));
        if (!pyoArray)
            throw PyException();

        PyObject* seq = pyoArray.get();

#ifdef Py_LIMITED_API
        const bool isList = PyList_Check(seq) != 0;
        Py_ssize_t size = isList ? PyList_Size(seq) : PyTuple_Size(seq);
        if (size < 0)
            throw PyException();
#else
        Py_ssize_t size = PySequence_Fast_GET_SIZE(seq);
#endif

        std::vector<T> out;
        out.reserve(static_cast<size_t>(size));
        for (Py_ssize_t i = 0; i < size; ++i)
        {
#ifdef Py_LIMITED_API
            PyObject* item = isList ? PyList_GetItem(seq, i) : PyTuple_GetItem(seq, i);
            if (!item)
                throw PyException();
#else
            PyObject* item = PySequence_Fast_GET_ITEM(seq, i);
#endif
            out.push_back(toScalar(item));
        }
        return out;
    }

} // anonymous namespace

/**
 * Converts from PyObject to vector.
 */
template <typename T>
std::vector<T> pyoToVector(
    PyObject* pyo,
    T(*ToScalar)(PyObject*))
{
    return pyoToVectorImpl<T>(pyo, ToScalar);
}

template <typename T>
std::vector<T> pyoToVector(
    PyObject* pyo,
    ObjectType* ot,
    T(*ToScalar)(PyObject*, ObjectType*))
{
    return pyoToVectorImpl<T>(pyo,
        [ot, ToScalar](PyObject* item) { return ToScalar(item, ot); });
}

/**
 * Converts from PyObject to bool.
 *
 * Accepts False, True and integers.
 */
bool pyoToBool(PyObject* pyo)
{
    if (pyo == Py_False)
        return false;
    if (pyo == Py_True)
        return true;
    if (PyInt_Check(pyo))
        return (PyInt_AS_LONG(pyo)) != 0;

    PyErr_Format(PyExc_TypeError, "Cannot convert %s to bool",
        pyo_typename(pyo).c_str());
    throw PyException();
}

std::vector<bool> pyoToBoolVector(PyObject* pyo)
{
    return pyoToVector<bool>(pyo, pyoToBool);
}

/**
 * Converts from PyObject to int.
 *
 * We do the equivalent of the Python int function, and then validate that
 * resulting integer is a valid C int (since Python integers are represented
 * by long in C).
 */
int pyoToInt(PyObject* pyo)
{
    PyObjectSP int_pyo = pyoShare(PyNumber_Int(pyo));

    if (!int_pyo)
        throw PyException();

    return IntegerCast<int>(PyInt_AS_LONG(int_pyo.get()));
}

std::vector<int> pyoToIntVector(PyObject* pyo)
{
    return pyoToVector<int>(pyo, pyoToInt);
}

/**
 * Converts from PyObject to long.
 *
 * We do the equivalent of the Python int function. The resulting integer
 * will be a long and is returned.
 */
long pyoToLong(PyObject* pyo)
{
    PyObjectSP int_pyo = pyoShare(PyNumber_Int(pyo));

    if (!int_pyo)
        throw PyException();

    return PyInt_AS_LONG(int_pyo.get());
}

std::vector<long> pyoToLongVector(PyObject* pyo)
{
    return pyoToVector<long>(pyo, pyoToLong);
}

/**
 * Converts from PyObject to size_t.
 *
 * We do the equivalent of the Python int function, and then validate that
 * resulting integer is positive.
 */
size_t pyoToSizeT(PyObject* pyo)
{
    PyObjectSP int_pyo = pyoShare(PyNumber_Int(pyo));

    if (!int_pyo)
        throw PyException();

    return IntegerCast<size_t>(PyInt_AS_LONG(int_pyo.get()));
}

std::vector<size_t> pyoToSizeTVector(PyObject* pyo)
{
    return pyoToVector<size_t>(pyo, pyoToSizeT);
}

/**
 * Converts from PyObject to double.
 *
 * We do the equivalent of the Python float function. Since Python represents
 * float as double in C, the resulting value is simply returned.
 */
double pyoToDouble(PyObject* pyo)
{
    PyObjectSP float_pyo = pyoShare(PyNumber_Float(pyo));

    if (!float_pyo)
        throw PyException();

#ifdef Py_LIMITED_API
    return pyFloat_AsDouble(float_pyo.get());
#else
    return PyFloat_AS_DOUBLE(float_pyo.get());
#endif
}

std::vector<double> pyoToDoubleVector(PyObject* pyo)
{
    return pyoToVector<double>(pyo, pyoToDouble);
}


// checks whether an input object is a string
bool pyoIsString(PyObject* pyo)
{
#if PY_MAJOR_VERSION < 3
    if (PyString_Check(pyo))
        return true;
    return false;
#else

#ifdef Py_LIMITED_API

    if (PyUnicode_Check(pyo))
    {
        Py_ssize_t size;
        const char* str = PyUnicode_AsUTF8AndSize(pyo, &size);

        // note that str is cached within the pyo itself
        // so that when we convert to string there is no extra cost

        if (str)
            return true;

        PyErr_Clear();
        return false;
    }

#else

    if (PyUnicode_Check(pyo) && PyUnicode_IS_READY(pyo))
    {
        int kind = PyUnicode_KIND(pyo);
        return kind == PyUnicode_1BYTE_KIND;
    }

#endif

    return false;

#endif
}


/**
 * Converts from PyObject to std::string.
 *
 * The input must be a Python string.
 */
std::string pyoToString(PyObject* pyo)
{
#if PY_MAJOR_VERSION < 3
    char* str = PyString_AsString(pyo);
    // documentation of PyString_AsString tells us that we must not de-allocate the
    // output returned - if it is NULL then a TypeError will have been raised
    if (!str)
        throw PyException();

    return std::string(str);
#else
    if (!pyoIsString(pyo))
    {
        PyErr_SetNone(PyExc_TypeError);
        throw PyException();
    }

#ifdef Py_LIMITED_API

    {
        Py_ssize_t size;
        const char* str = PyUnicode_AsUTF8AndSize(pyo, &size);

        // note that str is cached within the pyo itself

        if (str)
            return std::string(str);

        throw PyException();
    }

#else

    // pyoIsString guarantees that PyUnicode_DATA returns 1-byte array

    void* str = PyUnicode_DATA(pyo);
    if (!str)
        throw PyException();

    return std::string((const char*)str);

#endif

#endif
}

std::vector<std::string> pyoToStringVector(PyObject* pyo)
{
    return pyoToVector<std::string>(pyo, pyoToString);
}

bool pyoIsBytes(PyObject* pyo)
{
    if (PyBytes_Check(pyo))
        return true;
    return false;
}

std::string pyoToBytes(PyObject* pyo)
{
    if (!pyoIsBytes(pyo))
    {
        PyErr_SetNone(PyExc_TypeError);
        throw PyException();
    }

    Py_ssize_t size = PyBytes_Size(pyo);
    char* bytes = PyBytes_AsString(pyo);

    return std::string(bytes, bytes + size);
}

std::vector<std::string> pyoToBytesVector(PyObject* pyo)
{
    return pyoToVector<std::string>(pyo, pyoToBytes);
}

/**
 * Converts from PyObject to char.
 *
 * The input must be a Python string of length 1.
 */
char pyoToChar(PyObject* pyo)
{
    std::string str = pyoToString(pyo);
    if (str.length() != 1)
    {
        PyErr_Format(PyExc_TypeError, "%s: '%s' must be of size 1",
            __FUNCTION__, str.c_str());
        throw PyException();
    }

    return str[0];
}

std::vector<char> pyoToCharVector(PyObject* pyo)
{
    return pyoToVector<char>(pyo, pyoToChar);
}

/**
 * Converts from PyObject to Date.
 *
 * Accepts datetime.date as input, and also integers of the format YYYYMMDD.
 */
Date pyoToDate(PyObject* pyo)
{
    if (pyIsDate(pyo))
    {
        return pyToDate(pyo);
    }

    if (PyInt_Check(pyo))
    {
        long ymd = PyInt_AS_LONG(pyo);

        long year = ymd / 10000;
        long month = ymd / 100 % 100;
        long day = ymd % 100;

        return Date(year, month, day);
    }

    PyErr_Format(PyExc_TypeError, "%s: Cannot convert %s to Date",
        __FUNCTION__, pyo_typename(pyo).c_str());
    throw PyException();
}

std::vector<Date> pyoToDateVector(PyObject* pyo)
{
    return pyoToVector<Date>(pyo, pyoToDate);
}

/**
 * Converts from PyObject to ObjectSP.
 *
 * We provide the object type so that we can validate that we have the correct
 * class, and in the future to provide object coercion.
 *
 * Returns None as an empty object.
 */
ObjectConstSP pyoToObject(PyObject* pyo, ObjectType* ot)
{
    if (pyo == Py_None)
        return ObjectConstSP();

    if (PyObject_TypeCheck(pyo, SpiPyObjectType()))
    {
        ObjectConstSP obj = spiPyObjectGetObject((SpiPyObject*)pyo);

        if (!ot)
        {
            // no type checking required
            return obj;
        }
        if (ot->is_instance(obj))
        {
            return obj;
        }
    }

    const std::string srcName = pyo_typename(pyo);
    const char* dstName = ot ? ot->get_class_name() : "Object";
    PyErr_Format(PyExc_TypeError, "Cannot convert %s to %s",
        srcName.c_str(), dstName);
    throw PyException();
}

std::vector<ObjectConstSP> pyoToObjectVector(PyObject* pyo, ObjectType* ot)
{
    return pyoToVector<ObjectConstSP>(pyo, ot, pyoToObject);
}

SPI_END_NAMESPACE
