#ifndef SJSON_EXCEPTION_H
#define SJSON_EXCEPTION_H

#include <exception>
#include <string>

namespace sjson {

// 为了兼容性，应该只在尾部增加，避免改变对应的整型值
enum class SJsonErrorCode {
    UnexpectedEnd,
    UnexpectedToken,
    InvalidNumber,
    InvalidString,
    InvalidEscape,
    InvalidUnicode,
    InvalidUtf8,
    InvalidObject,
    InvalidArray,
    DuplicateKey,
    MaxDepthExceeded,
    DocumentTooLarge,
    OutOfMemory
};

class SJsonParseError : public std::exception {
private:
    std::string m_msg;

public:
    const SJsonErrorCode m_code;
    const unsigned row; // 合法值从 1 开始
    const unsigned column;

    explicit SJsonParseError(SJsonErrorCode code, const std::string& msg, unsigned r = 0,
                             unsigned c = 0)
        : m_msg(msg), m_code(code), row(r), column(c) {}

    const char* what() const noexcept override {
        return m_msg.c_str();
    }
};

enum class SJsonSerializeErrorCode { NonFiniteNumber, NumberSerializationFailed, InvalidUtf8 };

class SJsonSerializeError : public std::exception {
private:
    std::string m_msg;

public:
    const SJsonSerializeErrorCode m_code;

    explicit SJsonSerializeError(SJsonSerializeErrorCode code, const std::string& msg)
        : m_msg(msg), m_code(code) {}

    const char* what() const noexcept override {
        return m_msg.c_str();
    }
};

} // namespace sjson

#endif
