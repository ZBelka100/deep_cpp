#ifndef LESSON_11_UTF8_H_
#define LESSON_11_UTF8_H_

#include <string>

namespace cjson {

// Appends one Unicode scalar value, already validated by the caller.
inline void AppendUtf8(std::string& text, unsigned int codepoint) {
  constexpr unsigned int kAsciiLimit = 0x80;
  constexpr unsigned int kTwoByteLimit = 0x800;
  constexpr unsigned int kThreeByteLimit = 0x10000;
  constexpr unsigned int kContinuationPrefix = 0b10000000;
  constexpr unsigned int kContinuationMask = 0b00111111;

  const auto append_byte = [&](unsigned int byte) {
    text.push_back(static_cast<char>(byte));
  };
  const auto append_continuation = [&](unsigned int shift) {
    append_byte(kContinuationPrefix |
                ((codepoint >> shift) & kContinuationMask));
  };

  if (codepoint < kAsciiLimit) {
    // 0xxxxxxx
    append_byte(codepoint);
  } else if (codepoint < kTwoByteLimit) {
    // 110xxxxx 10xxxxxx
    append_byte(0b11000000 | (codepoint >> 6));
    append_continuation(0);
  } else if (codepoint < kThreeByteLimit) {
    // 1110xxxx 10xxxxxx 10xxxxxx
    append_byte(0b11100000 | (codepoint >> 12));
    append_continuation(6);
    append_continuation(0);
  } else {
    // 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
    append_byte(0b11110000 | (codepoint >> 18));
    append_continuation(12);
    append_continuation(6);
    append_continuation(0);
  }
}

}

#endif
