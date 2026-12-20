#pragma once
#include <QVector>
#include <QDebug>
#include <QMutex>
#include <algorithm>
#include <cassert>

template<typename T,size_t capacity>
class FRingBuf {

public:
    FRingBuf();
    [[nodiscard]] unsigned long size() const;
    void push(T newValue);
    void pushBlock(const T* data, size_t n);   // one lock for the whole block
    //T read();
    [[nodiscard]] QVector<T> getRecentWindows(size_t win_size) const;
    void clear();
    [[nodiscard]] uint64_t totalPushed() const; ///< returns total number of elements pushed since app start
    void setSampleRate(double hz);
    [[nodiscard]] double sampleRate() const;   // 0.0 until a source has spoken
    // Returns the n most recent elements AND the total-pushed counter,
    // both read atomically under the same lock — guarantees they're consistent.
    QVector<T> getRecentWindowsWithCount(size_t n, uint64_t &outTotalPushed) const;
    bool tryGetWindowSinceTrigger(uint64_t pushCountAtTrigger, size_t window_size, QVector<T> &outWindow) const;
    /// Sequence number of the oldest stored sample. Sequence numbers count every sample ever
    /// pushed (0, 1, 2...) and never go back, not even after clear().
    [[nodiscard]] uint64_t beginSeq() const;
    /// Sequence number one past the newest stored sample (equal to totalPushed()).
    [[nodiscard]] uint64_t endSeq() const;
    /// Copies samples [fromSeq, fromSeq + n) into `out` if ALL of them are still stored.
    /// Otherwise returns false and leaves `out` untouched. Never modifies the buffer.
    bool tryRead(uint64_t fromSeq, size_t n, QVector<T> &out) const;

private:
    T m_data[capacity] = {0};
    unsigned long m_write_index;
    unsigned long m_size;
    mutable QMutex m_mutex;
    uint64_t m_number_of_data_all_pushed = 0;
    double m_sample_rate = 0.0;

    [[nodiscard]] QVector<T> getRecentWindows_locked(size_t win_size) const;
};

template<typename T, size_t capacity>
FRingBuf<T,capacity>::FRingBuf(){
    m_write_index = 0;
    m_size = 0;
}

template<typename T, size_t capacity>
unsigned long FRingBuf<T,capacity>::size() const {
    QMutexLocker locker(&m_mutex);
    return m_size;
}

template<typename T, size_t capacity>
void FRingBuf<T,capacity>::push(T newValue) {
    QMutexLocker locker(&m_mutex);
    m_data[m_write_index] = newValue;
    // optimization trick: reset the write index to 0 when there is no remaining space
    m_write_index = (m_write_index + 1) % capacity;
    if(m_size < capacity){
        ++ m_size;
    }
    m_number_of_data_all_pushed++;
}

template<typename T, size_t capacity>
void FRingBuf<T,capacity>::clear() {
    QMutexLocker locker(&m_mutex);
    m_size = 0;   // forget the samples; the sequence numbers keep counting
}

/**
 *
 * @param win_size window size to retrieve
 * @return returns the most recent win_size elements currently present in the ring buffer
 * so the analyser can inspect recent samples instead of stale ones
 */
template<typename T, size_t capacity>
QVector<T> FRingBuf<T,capacity>::getRecentWindows(const size_t win_size) const {
    QMutexLocker locker(&m_mutex);
    return getRecentWindows_locked(win_size);
}

template<typename T, size_t capacity>
QVector<T> FRingBuf<T,capacity>::getRecentWindows_locked(size_t win_size) const {
    QVector<T> out;
    if (win_size == 0) return  out;
    if (win_size > m_size) win_size = m_size; // limit the requested window size to the analyser
    out.reserve(win_size);
    // keep a snapshot of the write index to avoid races and inconsistencies
    const size_t write_snapshot = m_write_index;

    // Calculate the start index using pure modulo arithmetic
    const size_t start = (write_snapshot + capacity - win_size) % capacity;

    // Number of elements until the physical end of the buffer
    const size_t first_part = std::min(win_size, capacity - start);

    // first part: from start to the end of the buffer
    for (size_t i = 0; i < first_part; ++i)
        out.push_back(m_data[start + i]);

    // second part: if wraparound is required
    const size_t remaining = win_size - first_part;
    for (size_t i = 0; i < remaining; ++i)
        out.push_back(m_data[i]);
    return  out;
}

template<typename T, size_t capacity>
uint64_t FRingBuf<T,capacity>::totalPushed() const {
    return m_number_of_data_all_pushed;
}

template<typename T, size_t capacity>
QVector<T> FRingBuf<T,capacity>::getRecentWindowsWithCount(size_t n, uint64_t &outTotalPushed) const {
    QMutexLocker locker(&m_mutex);
    outTotalPushed = m_number_of_data_all_pushed;
    return getRecentWindows_locked(n);
}

template<typename T, size_t capacity>
bool FRingBuf<T,capacity>::tryGetWindowSinceTrigger(const uint64_t pushCountAtTrigger, size_t window_size, QVector<T> &outWindow) const {
    QMutexLocker locker(&m_mutex);
    const uint64_t total = m_number_of_data_all_pushed;
    const uint64_t available = total - pushCountAtTrigger+1;
    if (available < window_size) {
        return false;
    }
    if (available > m_size) {
        return false;   // part of that range was overwritten or cleared
    }
    const QVector<T> recent = getRecentWindows_locked(available); // "available" (fixed), consistent with "total"
    outWindow = recent.mid(0, window_size);
    return true;
}

template<typename T, size_t capacity>
void FRingBuf<T,capacity>::pushBlock(const T* data, size_t n) {
    if (!data || n == 0) return;
    QMutexLocker locker(&m_mutex);

    // Count everything we were given, even what we cannot keep below.
    m_number_of_data_all_pushed += n;
    // A block larger than the whole buffer: only its tail can survive.
    if (n > capacity) {
        data += n - capacity;
        n = capacity;
    }
    // Copy in at most two segments: up to the physical end, then wrap to the start.
    const size_t first = std::min(n, capacity - static_cast<size_t>(m_write_index));
    std::copy(data, data + first, m_data + m_write_index);
    std::copy(data + first, data + n, m_data);   // empty range when no wrap-around

    m_write_index = (m_write_index + n) % capacity;
    m_size = std::min<size_t>(capacity, m_size + n);
}

template<typename T, size_t capacity>
void FRingBuf<T,capacity>::setSampleRate(const double hz) {
    QMutexLocker locker(&m_mutex);
    m_sample_rate = hz;
}

template<typename T, size_t capacity>
double FRingBuf<T,capacity>::sampleRate() const {
    QMutexLocker locker(&m_mutex);
    return m_sample_rate;
}

template<typename T, size_t capacity>
uint64_t FRingBuf<T,capacity>::beginSeq() const {
    QMutexLocker locker(&m_mutex);
    return m_number_of_data_all_pushed - m_size;
}

template<typename T, size_t capacity>
uint64_t FRingBuf<T,capacity>::endSeq() const {
    QMutexLocker locker(&m_mutex);
    return m_number_of_data_all_pushed;
}

template<typename T, size_t capacity>
bool FRingBuf<T,capacity>::tryRead(const uint64_t fromSeq, const size_t n, QVector<T> &out) const {
    QMutexLocker locker(&m_mutex);
    const uint64_t end = m_number_of_data_all_pushed;
    const uint64_t begin = end - m_size;
    if (fromSeq < begin || fromSeq > end || n > end - fromSeq) return false;
    // Everything from fromSeq up to the newest sample, then keep the first n.
    out = getRecentWindows_locked(end - fromSeq).mid(0, static_cast<qsizetype>(n));
    return true;
}