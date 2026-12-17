#include "json_writer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_set>

#include "utf8.h"

namespace cjson {
namespace {

constexpr std::size_t kSignalCheckInterval = 4096;

bool NeedsEscape(Py_UCS4 character) {
  return character < 0x20 || character == '"' || character == '\\';
}

class ActiveContainer {
 public:
  ActiveContainer(std::unordered_set<PyObject*>& active, PyObject* object)
      : active_(active), object_(object) {
    if (!active_.insert(object).second) {
      Fail(PyExc_ValueError, "circular reference in JSON object");
    }
  }
  ~ActiveContainer() { active_.erase(object_); }

 private:
  std::unordered_set<PyObject*>& active_;
  PyObject* object_;
};

class Writer {
 public:
  PyObject* BuildResult() const {
    return Checked(PyUnicode_DecodeUTF8(
        result_.data(), static_cast<Py_ssize_t>(result_.size()), "strict"));
  }

  void WriteValue(PyObject* object) {
    if (object == Py_None) {
      AppendAscii("null");
    } else if (PyBool_Check(object)) {
      AppendAscii(object == Py_True ? "true" : "false");
    } else if (PyLong_Check(object)) {
      // Use the built-in representation even for an int subclass.
      PythonRef text(Checked(PyLong_Type.tp_repr(object)));
      WriteNumber(text.Get());
    } else if (PyFloat_Check(object)) {
      if (!std::isfinite(PyFloat_AS_DOUBLE(object))) {
        Fail(PyExc_ValueError, "non-finite numbers are not valid JSON");
      }
      PythonRef text(Checked(PyFloat_Type.tp_repr(object)));
      WriteNumber(text.Get());
    } else if (PyUnicode_Check(object)) {
      WriteString(object);
    } else if (PyList_Check(object) || PyTuple_Check(object) ||
               PyDict_Check(object)) {
      RecursionGuard recursion;
      ActiveContainer container(active_, object);
      if (PyDict_Check(object)) {
        WriteObject(object);
      } else {
        WriteArray(object);
      }
    } else {
      PyErr_Format(PyExc_TypeError,
                   "object of type %.200s is not JSON serializable",
                   Py_TYPE(object)->tp_name);
      throw PythonError{};
    }
  }

 private:
  void CheckSignals(std::size_t characters) {
    // Each caller limits its next batch to the remaining interval.
    signal_counter_ += characters;
    if (signal_counter_ == kSignalCheckInterval) {
      signal_counter_ = 0;
      if (PyErr_CheckSignals() != 0) {
        throw PythonError{};
      }
    }
  }

  void AppendCodepoint(Py_UCS4 codepoint) {
    AppendUtf8(result_, codepoint);
    CheckSignals(1);
  }

  void AppendAscii(std::string_view text) {
    while (!text.empty()) {
      const auto count =
          std::min(text.size(), kSignalCheckInterval - signal_counter_);
      result_.append(text.data(), count);
      text.remove_prefix(count);
      CheckSignals(count);
    }
  }

  void WriteNumber(PyObject* text) {
    Py_ssize_t size = 0;
    const char* data = PyUnicode_AsUTF8AndSize(text, &size);
    if (data == nullptr) {
      throw PythonError{};
    }
    AppendAscii(std::string_view(data, static_cast<std::size_t>(size)));
  }

  void AppendEscape(Py_UCS4 character) {
    constexpr char kHexDigits[] = "0123456789abcdef";
    switch (character) {
      case '"':
        AppendAscii("\\\"");
        break;
      case '\\':
        AppendAscii("\\\\");
        break;
      case '\b':
        AppendAscii("\\b");
        break;
      case '\f':
        AppendAscii("\\f");
        break;
      case '\n':
        AppendAscii("\\n");
        break;
      case '\r':
        AppendAscii("\\r");
        break;
      case '\t':
        AppendAscii("\\t");
        break;
      default:
        AppendAscii("\\u00");
        AppendCodepoint(kHexDigits[character >> 4]);
        AppendCodepoint(kHexDigits[character & 0xf]);
    }
  }

  void WriteAsciiContents(PyObject* text) {
    const auto* data = PyUnicode_1BYTE_DATA(text);
    const auto length = static_cast<std::size_t>(PyUnicode_GET_LENGTH(text));
    std::size_t position = 0;
    while (position < length) {
      const auto start = position;
      const auto end =
          position +
          std::min(length - position, kSignalCheckInterval - signal_counter_);
      while (position < end && !NeedsEscape(data[position])) {
        ++position;
      }
      const auto count = position - start;
      result_.append(reinterpret_cast<const char*>(data + start), count);
      CheckSignals(count);
      if (position < end) {
        AppendEscape(data[position++]);
      }
    }
  }

  void WriteString(PyObject* text) {
    AppendCodepoint('"');
    if (PyUnicode_IS_ASCII(text)) {
      WriteAsciiContents(text);
    } else {
      const Py_ssize_t length = PyUnicode_GET_LENGTH(text);
      const int kind = PyUnicode_KIND(text);
      const void* data = PyUnicode_DATA(text);
      for (Py_ssize_t i = 0; i < length; ++i) {
        const Py_UCS4 character = PyUnicode_READ(kind, data, i);
        if (NeedsEscape(character)) {
          AppendEscape(character);
        } else if (character >= 0xd800 && character <= 0xdfff) {
          Fail(PyExc_ValueError, "unpaired surrogate in JSON string");
        } else {
          AppendCodepoint(character);
        }
      }
    }
    AppendCodepoint('"');
  }

  void WriteArray(PyObject* object) {
    const bool is_list = PyList_Check(object);
    const Py_ssize_t size =
        is_list ? PyList_GET_SIZE(object) : PyTuple_GET_SIZE(object);
    AppendCodepoint('[');
    for (Py_ssize_t i = 0; i < size; ++i) {
      if (is_list && PyList_GET_SIZE(object) != size) {
        Fail(PyExc_RuntimeError, "list changed size during JSON serialization");
      }
      // Signal handlers may mutate the parent while a child is serialized.
      // Keep the child alive independently of its slot in the parent.
      PythonRef item(Py_NewRef(is_list ? PyList_GET_ITEM(object, i)
                                       : PyTuple_GET_ITEM(object, i)));
      if (i != 0) {
        AppendCodepoint(',');
      }
      WriteValue(item.Get());
    }
    if (is_list && PyList_GET_SIZE(object) != size) {
      Fail(PyExc_RuntimeError, "list changed size during JSON serialization");
    }
    AppendCodepoint(']');
  }

  void WriteObject(PyObject* object) {
    // Use dict.items directly to preserve built-in behavior for subclasses.
    PythonRef items(Checked(PyObject_CallMethod(
        reinterpret_cast<PyObject*>(&PyDict_Type), "items", "(O)", object)));
    PythonRef iterator(Checked(PyObject_GetIter(items.Get())));
    AppendCodepoint('{');
    bool first = true;
    while (true) {
      // The pair keeps both objects alive if a signal handler changes the dict.
      PythonRef item(PyIter_Next(iterator.Get()));
      if (item.Get() == nullptr) {
        if (PyErr_Occurred()) {
          throw PythonError{};
        }
        break;
      }
      PyObject* key = PyTuple_GET_ITEM(item.Get(), 0);
      PyObject* value = PyTuple_GET_ITEM(item.Get(), 1);
      if (!PyUnicode_Check(key)) {
        Fail(PyExc_TypeError, "JSON object keys must be strings");
      }
      if (!first) {
        AppendCodepoint(',');
      }
      first = false;
      WriteString(key);
      AppendCodepoint(':');
      WriteValue(value);
    }
    AppendCodepoint('}');
  }

  std::string result_;
  std::unordered_set<PyObject*> active_;
  std::size_t signal_counter_ = 0;
};

}

PyObject* Dumps(PyObject* object) {
  Writer writer;
  writer.WriteValue(object);
  return writer.BuildResult();
}

}
