#include "python_ref.h"

#include <exception>
#include <new>
#include <stdexcept>

#include "json_parser.h"
#include "json_writer.h"

namespace {

template <class Function>
PyObject* TranslateExceptions(Function&& function) noexcept {
  try {
    return function();
  } catch (const cjson::PythonError&) {
    if (!PyErr_Occurred()) {
      PyErr_SetString(PyExc_SystemError, "missing JSON exception");
    }
  } catch (const std::bad_alloc&) {
    PyErr_NoMemory();
  } catch (const std::length_error&) {
    PyErr_SetString(PyExc_OverflowError, "JSON value is too large");
  } catch (const std::exception& error) {
    PyErr_SetString(PyExc_RuntimeError, error.what());
  } catch (...) {
    PyErr_SetString(PyExc_RuntimeError, "unexpected C++ exception");
  }
  return nullptr;
}

PyObject* Loads(PyObject*, PyObject* args, PyObject* keywords) {
  return TranslateExceptions([&]() -> PyObject* {
    PyObject* text = nullptr;
    static const char* keyword_names[] = {"text", nullptr};
    if (!PyArg_ParseTupleAndKeywords(args, keywords, "O:loads",
                                     const_cast<char**>(keyword_names),
                                     &text)) {
      return nullptr;
    }
    return cjson::Loads(text);
  });
}

PyObject* Dumps(PyObject*, PyObject* args, PyObject* keywords) {
  return TranslateExceptions([&]() -> PyObject* {
    PyObject* object = nullptr;
    static const char* keyword_names[] = {"obj", nullptr};
    if (!PyArg_ParseTupleAndKeywords(args, keywords, "O:dumps",
                                     const_cast<char**>(keyword_names),
                                     &object)) {
      return nullptr;
    }
    return cjson::Dumps(object);
  });
}

template <class Function>
PyCFunction AsMethod(Function function) {
  return reinterpret_cast<PyCFunction>(reinterpret_cast<void (*)()>(function));
}

PyMethodDef module_methods[] = {
    {"loads", AsMethod(Loads), METH_VARARGS | METH_KEYWORDS,
     "loads(text) -> object\n"
     "Parse strict UTF-8 JSON."},
    {"dumps", AsMethod(Dumps), METH_VARARGS | METH_KEYWORDS,
     "dumps(obj) -> str\n"
     "Serialize an object as compact JSON."},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef module_definition = {
    PyModuleDef_HEAD_INIT,
    "cjson",
    "JSON parser and serializer implemented with the Python/C API.",
    0,
    module_methods,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
};

}

PyMODINIT_FUNC PyInit_cjson() { return PyModule_Create(&module_definition); }
