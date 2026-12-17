#ifndef SERIALIZER_H
#define SERIALIZER_H

#include <cstdint>
#include <istream>
#include <limits>
#include <ostream>
#include <string>
#include <type_traits>

enum class Error { NoError, CorruptedArchive };

class Serializer {
   public:
    explicit Serializer(std::ostream& out) : out_(out) {}

    template <class T>
    Error save(T& object) {
        return object.serialize(*this);
    }

    template <class... ArgsT>
    Error operator()(const ArgsT&... args) {
        return process(args...);
    }

   private:
    static constexpr char Separator = ' ';

    Error process() { return Error::NoError; }

    template <class T, class... ArgsT>
    Error process(const T& value, const ArgsT&... args) {
        if (write(value) != Error::NoError) {
            return Error::CorruptedArchive;
        }
        return process(args...);
    }

    template <class T>
    Error write(const T& value) {
        if constexpr (std::is_same_v<T, bool> ||
                      std::is_same_v<T, std::uint64_t>) {
            // Unformatted output keeps the archive independent of stream flags.
            std::string text;
            if constexpr (std::is_same_v<T, bool>) {
                text = value ? "true" : "false";
            } else {
                text = std::to_string(value);
            }
            out_.write(text.data(), static_cast<std::streamsize>(text.size()));
            out_.put(Separator);
            return out_ ? Error::NoError : Error::CorruptedArchive;
        } else {
            return Error::CorruptedArchive;
        }
    }

    std::ostream& out_;
};

class Deserializer {
   public:
    explicit Deserializer(std::istream& in) : in_(in) {}

    template <class T>
    Error load(T& object) {
        return object.serialize(*this);
    }

    template <class... ArgsT>
    Error operator()(ArgsT&... args) {
        return process(args...);
    }

   private:
    Error process() { return Error::NoError; }

    template <class T, class... ArgsT>
    Error process(T& value, ArgsT&... args) {
        if (read(value) != Error::NoError) {
            return Error::CorruptedArchive;
        }
        return process(args...);
    }

    template <class T>
    Error read(T& value) {
        if constexpr (std::is_same_v<T, bool> ||
                      std::is_same_v<T, std::uint64_t>) {
            std::string text;
            // Validate the entire token even if the caller set an input width.
            in_.width(0);
            if (!(in_ >> text)) {
                return Error::CorruptedArchive;
            }
            if constexpr (std::is_same_v<T, bool>) {
                if (text == "true") {
                    value = true;
                } else if (text == "false") {
                    value = false;
                } else {
                    return Error::CorruptedArchive;
                }
            } else {
                std::uint64_t result = 0;
                constexpr auto maximum =
                    std::numeric_limits<std::uint64_t>::max();
                for (const char digit : text) {
                    if (digit < '0' || digit > '9') {
                        return Error::CorruptedArchive;
                    }
                    const auto number = static_cast<std::uint64_t>(digit - '0');
                    if (result > (maximum - number) / 10) {
                        return Error::CorruptedArchive;
                    }
                    result = result * 10 + number;
                }
                value = result;
            }
            return Error::NoError;
        } else {
            return Error::CorruptedArchive;
        }
    }

    std::istream& in_;
};

#endif
