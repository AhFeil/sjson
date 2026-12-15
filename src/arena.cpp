#include "sjson/bjson_inner.hpp"
#include <cstdlib>

namespace bjson {

Arena::~Arena() {
    free(m_data);
    m_data = nullptr;
    m_size = 0;
}

bool Arena::allocate(size_t size) {
    m_data = static_cast<std::byte*>(std::malloc(size));
    if (m_data == nullptr) {
        return false;
    }
    m_size = size;
    return true;
}

void* Arena::data() noexcept {
    return m_data;
}
const void* Arena::data() const noexcept {
    return m_data;
}

size_t Arena::size() const noexcept {
    return m_size;
}

void* Arena::get_ptr(uint32_t offset) noexcept {
    return m_data + offset;
}

const void* Arena::get_ptr(uint32_t offset) const noexcept {
    return m_data + offset;
}

} // namespace bjson
