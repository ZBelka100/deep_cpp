#include "json_parser.h"

#include <cmath>
#include <cstddef>
#include <string>

#include "utf8.h"

namespace cjson {
namespace {

constexpr Py_ssize_t kSignalCheckInterval = 4096;

bool IsSpace(int symbol) {
  return symbol == ' ' || symbol == '\t' || symbol == '\r' || symbol == '\n';
}

bool IsDigit(int symbol) { return symbol >= '0' && symbol <= '9'; }

class Parser {
 public:
  explicit Parser(PyObject* text) {
    if (PyUnicode_Check(text)) {
      data_ = PyUnicode_AsUTF8AndSize(text, &size_);
      if (data_ == nullptr) {
        throw PythonError{};
      }
    } else if (PyBytes_Check(text)) {
      data_ = PyBytes_AS_STRING(text);
      size_ = PyBytes_GET_SIZE(text);
    } else {
      Fail(PyExc_TypeError, "JSON input must be str or bytes");
    }
  }

  PyObject* Parse() {
    SkipSpace();
    PythonRef value(ParseValue());
    RequireEnd();
    return value.Release();
  }

 private:
  [[noreturn]] void Error(const char* message) const {
    PyErr_Format(PyExc_ValueError, "%s at byte %zd", message, position_);
    throw PythonError{};
  }

  int Peek() const {
    return position_ == size_ ? -1
                              : static_cast<unsigned char>(data_[position_]);
  }

  int Take() {
    const int symbol = Peek();
    if (symbol >= 0) {
      ++position_;
      if (position_ % kSignalCheckInterval == 0) {
        if (PyErr_CheckSignals() < 0) {
          throw PythonError{};
        }
      }
    }
    return symbol;
  }

  void SkipSpace() {
    while (IsSpace(Peek())) {
      Take();
    }
  }

  void Expect(int symbol, const char* message) {
    if (Take() != symbol) {
      Error(message);
    }
  }

  void RequireEnd() {
    SkipSpace();
    if (Peek() != -1) {
      Error("Unexpected data after JSON value");
    }
  }

  void ReadLiteral(const char* literal) {
    for (const char* current = literal; *current != '\0'; ++current) {
      if (Take() != *current) {
        Error("Invalid JSON literal");
      }
    }
  }

  unsigned int ReadHex() {
    unsigned int value = 0;
    for (int i = 0; i < 4; ++i) {
      const int symbol = Take();
      unsigned int digit;
      if (symbol >= '0' && symbol <= '9') {
        digit = static_cast<unsigned int>(symbol - '0');
      } else if (symbol >= 'a' && symbol <= 'f') {
        digit = static_cast<unsigned int>(symbol - 'a' + 10);
      } else if (symbol >= 'A' && symbol <= 'F') {
        digit = static_cast<unsigned int>(symbol - 'A' + 10);
      } else {
        Error("Expected four hexadecimal digits after '\\u'");
      }
      value = value * 16 + digit;
    }
    return value;
  }

  void ReadEscape(std::string& text) {
    switch (Take()) {
      case '"':
        text.push_back('"');
        break;
      case '\\':
        text.push_back('\\');
        break;
      case '/':
        text.push_back('/');
        break;
      case 'b':
        text.push_back('\b');
        break;
      case 'f':
        text.push_back('\f');
        break;
      case 'n':
        text.push_back('\n');
        break;
      case 'r':
        text.push_back('\r');
        break;
      case 't':
        text.push_back('\t');
        break;
      case 'u': {
        unsigned int codepoint = ReadHex();
        if (codepoint >= 0xd800 && codepoint <= 0xdbff) {
          Expect('\\', "High surrogate must be followed by a low surrogate");
          Expect('u', "High surrogate must be followed by a low surrogate");
          const unsigned int low = ReadHex();
          if (low < 0xdc00 || low > 0xdfff) {
            Error("Invalid low surrogate");
          }
          codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
        } else if (codepoint >= 0xdc00 && codepoint <= 0xdfff) {
          Error("Unexpected low surrogate");
        }
        AppendUtf8(text, codepoint);
        break;
      }
      default:
        Error("Invalid escape in JSON string");
    }
  }

  PyObject* ParseString() {
    Expect('"', "Expected a JSON string");
    Py_ssize_t fragment_start = position_;
    std::string text;
    bool has_escapes = false;
    while (true) {
      const int symbol = Take();
      if (symbol == -1) {
        Error("Unterminated JSON string");
      }
      if (symbol == '"') {
        const Py_ssize_t fragment_size = position_ - 1 - fragment_start;
        if (!has_escapes) {
          return Checked(PyUnicode_DecodeUTF8(data_ + fragment_start,
                                              fragment_size, "strict"));
        }
        text.append(data_ + fragment_start,
                    static_cast<std::size_t>(fragment_size));
        return Checked(PyUnicode_DecodeUTF8(
            text.data(), static_cast<Py_ssize_t>(text.size()), "strict"));
      }
      if (symbol < 0x20) {
        Error("Unescaped control character in JSON string");
      }
      if (symbol == '\\') {
        text.append(data_ + fragment_start,
                    static_cast<std::size_t>(position_ - 1 - fragment_start));
        ReadEscape(text);
        fragment_start = position_;
        has_escapes = true;
      }
    }
  }

  PyObject* ParseNumber() {
    const Py_ssize_t start = position_;
    if (Peek() == '-') {
      Take();
    }
    if (Peek() == '0') {
      Take();
      if (IsDigit(Peek())) {
        Error("Leading zero in JSON number");
      }
    } else if (IsDigit(Peek())) {
      do {
        Take();
      } while (IsDigit(Peek()));
    } else {
      Error("Expected digit in JSON number");
    }
    bool is_float = false;
    if (Peek() == '.') {
      is_float = true;
      Take();
      if (!IsDigit(Peek())) {
        Error("Expected digit after decimal point");
      }
      do {
        Take();
      } while (IsDigit(Peek()));
    }
    if (Peek() == 'e' || Peek() == 'E') {
      is_float = true;
      Take();
      if (Peek() == '+' || Peek() == '-') {
        Take();
      }
      if (!IsDigit(Peek())) {
        Error("Expected digit in JSON exponent");
      }
      do {
        Take();
      } while (IsDigit(Peek()));
    }
    const Py_ssize_t length = position_ - start;
    if (!is_float) {
      const std::string number_text(data_ + start,
                                    static_cast<std::size_t>(length));
      return Checked(PyLong_FromString(number_text.c_str(), nullptr, 10));
    }
    char* end = nullptr;
    const double value = PyOS_string_to_double(data_ + start, &end, nullptr);
    if (PyErr_Occurred()) {
      throw PythonError{};
    }
    if (end != data_ + position_) {
      Error("Invalid JSON number");
    }
    if (!std::isfinite(value)) {
      Error("JSON number is outside the finite float range");
    }
    return Checked(PyFloat_FromDouble(value));
  }

  PyObject* ParseArray() {
    RecursionGuard guard;
    Take();
    PythonRef result(Checked(PyList_New(0)));
    SkipSpace();
    if (Peek() == ']') {
      Take();
      return result.Release();
    }
    while (true) {
      PythonRef item(ParseValue());
      if (PyList_Append(result.Get(), item.Get()) < 0) {
        throw PythonError{};
      }
      SkipSpace();
      const int separator = Take();
      if (separator == ']') {
        return result.Release();
      }
      if (separator != ',') {
        Error("Expected ',' or ']' after array item");
      }
      SkipSpace();
    }
  }

  PyObject* ParseObject() {
    RecursionGuard guard;
    Take();
    PythonRef result(Checked(PyDict_New()));
    SkipSpace();
    if (Peek() == '}') {
      Take();
      return result.Release();
    }
    while (true) {
      PythonRef key(ParseString());
      SkipSpace();
      Expect(':', "Expected ':' after object key");
      SkipSpace();
      PythonRef value(ParseValue());
      if (PyDict_SetItem(result.Get(), key.Get(), value.Get()) < 0) {
        throw PythonError{};
      }
      SkipSpace();
      const int separator = Take();
      if (separator == '}') {
        return result.Release();
      }
      if (separator != ',') {
        Error("Expected ',' or '}' after object value");
      }
      SkipSpace();
    }
  }

  PyObject* ParseValue() {
    switch (Peek()) {
      case '"':
        return ParseString();
      case '[':
        return ParseArray();
      case '{':
        return ParseObject();
      case 't':
        ReadLiteral("true");
        return Py_NewRef(Py_True);
      case 'f':
        ReadLiteral("false");
        return Py_NewRef(Py_False);
      case 'n':
        ReadLiteral("null");
        return Py_NewRef(Py_None);
      default:
        if (Peek() == '-' || IsDigit(Peek())) {
          return ParseNumber();
        }
        Error("Expected a JSON value");
    }
  }

  const char* data_ = nullptr;
  Py_ssize_t size_ = 0;
  Py_ssize_t position_ = 0;
};

}

PyObject* Loads(PyObject* text) {
  Parser parser(text);
  return parser.Parse();
}

}
