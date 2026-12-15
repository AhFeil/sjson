
template <typename T>
class CounterGuard {
private:
    T& m_counter;

public:
    CounterGuard(T& counter) : m_counter(counter) {
        ++m_counter;
    }
    ~CounterGuard() {
        --m_counter;
    }
    CounterGuard(const CounterGuard&) = delete;
    CounterGuard& operator=(const CounterGuard&) = delete;
};
