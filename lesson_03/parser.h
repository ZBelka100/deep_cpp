#ifndef PARSER_H
#define PARSER_H

#include <cstdint>
#include <functional>
#include <string>

class TokenParser
{
public:
    using Callback = std::function<void()>;
    using DigitTokenCallback = std::function<void(std::uint64_t)>;
    using StringTokenCallback = std::function<void(const std::string&)>;

    void setStartCallback(Callback callback = {});
    void setEndCallback(Callback callback = {});
    void setDigitTokenCallback(DigitTokenCallback callback = {});
    void setStringTokenCallback(StringTokenCallback callback = {});

    void parse(const std::string& text) const;

private:
    Callback start_callback_;
    Callback end_callback_;
    DigitTokenCallback digit_token_callback_;
    StringTokenCallback string_token_callback_;
};

#endif
