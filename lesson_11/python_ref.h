#ifndef LESSON_11_PYTHON_REF_H_
#define LESSON_11_PYTHON_REF_H_

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <utility>

namespace cjson {

struct PythonError {};

inline PyObject* Checked(PyObject* object) {
  if (object == nullptr) {
    throw PythonError{};
  }
  return object;
}

[[noreturn]] inline void Fail(PyObject* exception, const char* message) {
  PyErr_SetString(exception, message);
  throw PythonError{};
}

class PythonRef {
 public:
  explicit PythonRef(PyObject* object) noexcept : object_(object) {}
  ~PythonRef() { Py_XDECREF(object_); }

  PythonRef(const PythonRef&) = delete;
  PythonRef& operator=(const PythonRef&) = delete;

  PyObject* Get() const noexcept { return object_; }
  PyObject* Release() noexcept { return std::exchange(object_, nullptr); }

 private:
  PyObject* object_;
};

class RecursionGuard {
 public:
  RecursionGuard() {
    if (Py_EnterRecursiveCall(" while processing JSON") != 0) {
      throw PythonError{};
    }
  }
  ~RecursionGuard() { Py_LeaveRecursiveCall(); }

  RecursionGuard(const RecursionGuard&) = delete;
  RecursionGuard& operator=(const RecursionGuard&) = delete;
};

}

#endif
