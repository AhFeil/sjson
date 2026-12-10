#ifndef SJSON_EXCEPTION_H
#define SJSON_EXCEPTION_H

#include <exception>
#include <string>

namespace sjson {

class SJsonParseError : public std::exception {
private:
    std::string m_msg;
    int row; // 合法值从 1 开始
    int column;

public:
    explicit SJsonParseError(const std::string& msg, int r = 0, int c = 0)
        : m_msg(msg), row(r), column(c) {}
    const char* what() const noexcept override {
        return m_msg.c_str();
    }
};

class SJsonSerializeError : public std::exception {
private:
    std::string m_msg;

public:
    explicit SJsonSerializeError(const std::string& msg) : m_msg(msg) {}
    const char* what() const noexcept override {
        return m_msg.c_str();
    }
};

} // namespace sjson

#endif
