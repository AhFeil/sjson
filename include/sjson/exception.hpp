#ifndef SJSON_EXCEPTION_H
#define SJSON_EXCEPTION_H

#include <exception>
#include <string>

namespace sjson {

class SJsonParseError : public std::exception {
private:
    std::string m_msg;
    unsigned row; // 合法值从 1 开始
    unsigned column;

public:
    explicit SJsonParseError(const std::string& msg, unsigned r = 0, unsigned c = 0)
        : m_msg(msg), row(r), column(c) {}
    const char* what() const noexcept override {
        return m_msg.c_str();
    }
    unsigned row_num() const noexcept {
        return row;
    }
    unsigned column_num() const noexcept {
        return column;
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
