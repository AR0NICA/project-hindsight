/**
 * Project Hindsight - Ring Buffer Template
 *
 * A fixed-size circular buffer for storing historical data samples.
 * Used for bandwidth history, graph rendering, and time-series analysis.
 *
 * Thread Safety: NOT thread-safe. External synchronization required
 * for concurrent access.
 */

#ifndef HINDSIGHT_UTILS_RING_BUFFER_H
#define HINDSIGHT_UTILS_RING_BUFFER_H

#include <array>
#include <cstddef>
#include <stdexcept>
#include <algorithm>
#include <numeric>
#include <functional>

namespace hindsight
{
    namespace utils
    {

        /**
         * Fixed-size circular buffer template.
         *
         * Stores up to N elements of type T. When full, new elements
         * overwrite the oldest ones (FIFO behavior).
         *
         * @tparam T Element type (should be default-constructible)
         * @tparam N Maximum capacity (compile-time constant)
         */
        template <typename T, size_t N>
        class RingBuffer
        {
        public:
            static_assert(N > 0, "RingBuffer capacity must be greater than 0");

            using value_type = T;
            using size_type = size_t;
            using reference = T &;
            using const_reference = const T &;

            /**
             * Default constructor. Creates an empty buffer.
             */
            RingBuffer() : m_head(0), m_tail(0), m_count(0), m_data{} {}

            /**
             * Adds an element to the back of the buffer.
             * If the buffer is full, the oldest element is overwritten.
             *
             * @param value The value to add
             */
            void push_back(const T &value)
            {
                m_data[m_tail] = value;
                m_tail = (m_tail + 1) % N;

                if (m_count < N)
                {
                    ++m_count;
                }
                else
                {
                    // Buffer was full, advance head (oldest element overwritten)
                    m_head = (m_head + 1) % N;
                }
            }

            /**
             * Adds an element to the back of the buffer (move semantics).
             *
             * @param value The value to add (moved)
             */
            void push_back(T &&value)
            {
                m_data[m_tail] = std::move(value);
                m_tail = (m_tail + 1) % N;

                if (m_count < N)
                {
                    ++m_count;
                }
                else
                {
                    m_head = (m_head + 1) % N;
                }
            }

            /**
             * Removes and returns the oldest element from the buffer.
             *
             * @return The removed element
             * @throws std::out_of_range if buffer is empty
             */
            T pop_front()
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::pop_front: buffer is empty");
                }

                T value = std::move(m_data[m_head]);
                m_head = (m_head + 1) % N;
                --m_count;

                return value;
            }

            /**
             * Returns a reference to the oldest element.
             *
             * @return Reference to the front element
             * @throws std::out_of_range if buffer is empty
             */
            reference front()
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::front: buffer is empty");
                }
                return m_data[m_head];
            }

            const_reference front() const
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::front: buffer is empty");
                }
                return m_data[m_head];
            }

            /**
             * Returns a reference to the newest element.
             *
             * @return Reference to the back element
             * @throws std::out_of_range if buffer is empty
             */
            reference back()
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::back: buffer is empty");
                }
                size_t idx = (m_tail == 0) ? (N - 1) : (m_tail - 1);
                return m_data[idx];
            }

            const_reference back() const
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::back: buffer is empty");
                }
                size_t idx = (m_tail == 0) ? (N - 1) : (m_tail - 1);
                return m_data[idx];
            }

            /**
             * Accesses element by logical index (0 = oldest, count-1 = newest).
             *
             * @param index Logical index
             * @return Reference to the element
             * @throws std::out_of_range if index is out of bounds
             */
            reference at(size_type index)
            {
                if (index >= m_count)
                {
                    throw std::out_of_range("RingBuffer::at: index out of range");
                }
                return m_data[(m_head + index) % N];
            }

            const_reference at(size_type index) const
            {
                if (index >= m_count)
                {
                    throw std::out_of_range("RingBuffer::at: index out of range");
                }
                return m_data[(m_head + index) % N];
            }

            /**
             * Accesses element by logical index (unchecked).
             *
             * @param index Logical index
             * @return Reference to the element
             */
            reference operator[](size_type index)
            {
                return m_data[(m_head + index) % N];
            }

            const_reference operator[](size_type index) const
            {
                return m_data[(m_head + index) % N];
            }

            /**
             * Returns the number of elements currently in the buffer.
             */
            size_type size() const { return m_count; }

            /**
             * Returns the maximum capacity of the buffer.
             */
            constexpr size_type capacity() const { return N; }

            /**
             * Checks if the buffer is empty.
             */
            bool empty() const { return m_count == 0; }

            /**
             * Checks if the buffer is full.
             */
            bool full() const { return m_count == N; }

            /**
             * Removes all elements from the buffer.
             */
            void clear()
            {
                m_head = 0;
                m_tail = 0;
                m_count = 0;
            }

            // --- Aggregate Operations ---

            /**
             * Calculates the sum of all elements.
             *
             * @return Sum of elements, or T{} if empty
             */
            T sum() const
            {
                T result{};
                for (size_t i = 0; i < m_count; ++i)
                {
                    result += (*this)[i];
                }
                return result;
            }

            /**
             * Calculates the average of all elements.
             *
             * @return Average value, or T{} if empty
             */
            template <typename R = double>
            R average() const
            {
                if (m_count == 0)
                    return R{};
                return static_cast<R>(sum()) / static_cast<R>(m_count);
            }

            /**
             * Finds the minimum element.
             *
             * @return Minimum value
             * @throws std::out_of_range if buffer is empty
             */
            T min() const
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::min: buffer is empty");
                }

                T result = (*this)[0];
                for (size_t i = 1; i < m_count; ++i)
                {
                    if ((*this)[i] < result)
                    {
                        result = (*this)[i];
                    }
                }
                return result;
            }

            /**
             * Finds the maximum element.
             *
             * @return Maximum value
             * @throws std::out_of_range if buffer is empty
             */
            T max() const
            {
                if (m_count == 0)
                {
                    throw std::out_of_range("RingBuffer::max: buffer is empty");
                }

                T result = (*this)[0];
                for (size_t i = 1; i < m_count; ++i)
                {
                    if ((*this)[i] > result)
                    {
                        result = (*this)[i];
                    }
                }
                return result;
            }

            /**
             * Returns the last N elements as a contiguous array.
             * Useful for graph rendering where chronological order is needed.
             *
             * @param out Output array to fill
             * @param maxCount Maximum number of elements to copy
             * @return Actual number of elements copied
             */
            size_type copyToArray(T *out, size_type maxCount) const
            {
                size_type copyCount = (maxCount < m_count) ? maxCount : m_count;
                for (size_type i = 0; i < copyCount; ++i)
                {
                    out[i] = (*this)[i];
                }
                return copyCount;
            }

            // --- Iterator Support ---

            /**
             * Forward iterator for RingBuffer.
             */
            class iterator
            {
            public:
                using iterator_category = std::forward_iterator_tag;
                using value_type = T;
                using difference_type = std::ptrdiff_t;
                using pointer = T *;
                using reference = T &;

                iterator(RingBuffer *buf, size_type pos) : m_buf(buf), m_pos(pos) {}

                reference operator*() { return (*m_buf)[m_pos]; }
                pointer operator->() { return &(*m_buf)[m_pos]; }

                iterator &operator++()
                {
                    ++m_pos;
                    return *this;
                }
                iterator operator++(int)
                {
                    iterator tmp = *this;
                    ++m_pos;
                    return tmp;
                }

                bool operator==(const iterator &other) const { return m_pos == other.m_pos; }
                bool operator!=(const iterator &other) const { return m_pos != other.m_pos; }

            private:
                RingBuffer *m_buf;
                size_type m_pos;
            };

            class const_iterator
            {
            public:
                using iterator_category = std::forward_iterator_tag;
                using value_type = T;
                using difference_type = std::ptrdiff_t;
                using pointer = const T *;
                using reference = const T &;

                const_iterator(const RingBuffer *buf, size_type pos) : m_buf(buf), m_pos(pos) {}

                reference operator*() const { return (*m_buf)[m_pos]; }
                pointer operator->() const { return &(*m_buf)[m_pos]; }

                const_iterator &operator++()
                {
                    ++m_pos;
                    return *this;
                }
                const_iterator operator++(int)
                {
                    const_iterator tmp = *this;
                    ++m_pos;
                    return tmp;
                }

                bool operator==(const const_iterator &other) const { return m_pos == other.m_pos; }
                bool operator!=(const const_iterator &other) const { return m_pos != other.m_pos; }

            private:
                const RingBuffer *m_buf;
                size_type m_pos;
            };

            iterator begin() { return iterator(this, 0); }
            iterator end() { return iterator(this, m_count); }
            const_iterator begin() const { return const_iterator(this, 0); }
            const_iterator end() const { return const_iterator(this, m_count); }
            const_iterator cbegin() const { return const_iterator(this, 0); }
            const_iterator cend() const { return const_iterator(this, m_count); }

        private:
            size_type m_head;  // Index of oldest element
            size_type m_tail;  // Index where next element will be written
            size_type m_count; // Current number of elements
            std::array<T, N> m_data;
        };

    } // namespace utils
} // namespace hindsight

#endif // HINDSIGHT_UTILS_RING_BUFFER_H
