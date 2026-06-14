
// this class is alternative to std::cin >> a >> b
// it does not use iostream library
// 2.5x faster than std::cin, even with sync_with_stdio(false) and cin.tie(nullptr) optimizations.

#include <unistd.h>
#include <cstring>
#include <cctype>
#include <cstdint>
#include <concepts>
#include <chrono>

// just for std::cout to test mycin
#include <iostream>

namespace mystd {

template <uint32_t SIZE>
class MyIstream
{
private:
    // linux page is 4 KB, but getting better results with 8 KB reads at a time
    static constexpr uint32_t READ_SIZE = 8192;

    // only the first SIZE bytes will be used normally
    // to avoid 2 syscalls around the buffer boundary, we keep additional buffer of READ_SIZE
    // and copy the overrun bytes to the front 
    char buffer[SIZE + READ_SIZE];
    uint32_t buf_start{0};
    uint32_t buf_size{0};

    // static_assert to check if SIZE is a power of 2
    static_assert(SIZE && !(SIZE & (SIZE - 1)), "SIZE must be a power of 2");
    static_assert(SIZE >= READ_SIZE, "SIZE must be at least 8192");

    uint64_t total_read_time{0};
    uint32_t read_calls{0};

    // reads min(READ_SIZE, SIZE-buf_size) bytes from stdin by ::read(fd = 0, buffer, length) syscall
    void read()
    {
        if (buf_size == SIZE)
        {
            return;
        }
        uint32_t toRead = READ_SIZE;
        if (toRead > SIZE - buf_size)
        {
            toRead = SIZE - buf_size;
        }
        auto write_pos = (buf_start + buf_size) & (SIZE-1);

        auto t1 = std::chrono::steady_clock::now();
        auto bytes_read = ::read(0, buffer + write_pos, toRead);
        auto t2 = std::chrono::steady_clock::now();
        total_read_time += std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1).count();
        read_calls++;
        if (bytes_read > 0)
        {
            buf_size += bytes_read;
            buf_start &= (SIZE-1);
            if (write_pos < SIZE && buf_start + buf_size >= SIZE) [[unlikely]]
            {
                std::memcpy(buffer, buffer + SIZE, buf_start + buf_size - SIZE);
            }
        }
    }

    void skip_leading_whitespaces()
    {
        while (true)
        {
            while (buf_size > 0 && std::isspace(buffer[buf_start & (SIZE-1)]))
            {
                ++buf_start;
                --buf_size;
            }
            if (buf_size > 0) break;
            read();
        }
    }
public:

    void print_stats()
    {
        std::cout << "total_read_time = " << total_read_time << "\n";
        std::cout << "read_calls = " << read_calls << "\n";
    }

    template <typename T>
    requires std::is_integral_v<T>
    MyIstream& operator>>(T& x)
    {
        skip_leading_whitespaces();
        bool negative = false;
        if constexpr (std::is_signed_v<T>)
        {
            if (buffer[buf_start & (SIZE-1)] == '-')
            {
                negative = true;
                ++buf_start;
                --buf_size;
            }
        }
        x = 0;
        while (true)
        {
            while (buf_size > 0)
            {
                char ch = buffer[buf_start & (SIZE-1)];
                if (ch >= '0' && ch <= '9')
                {
                    x = x * 10ULL + (ch - '0');
                    ++buf_start;
                    --buf_size;
                }
                else
                {
                    break;
                }
            }
            if (buf_size == 0)
            {
                read();
                if (buf_size == 0) break; // EOF
            }
            else break; // hit whitespace or non-digit
        }
        if (negative)
        {
            x = -x;
        }
        return *this;
    }
};
    MyIstream<65536> mycin;
}

int main()
{
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(nullptr);
    auto start = std::chrono::steady_clock::now();
    uint64_t sum = 0;
    int x = 0;
    for (int i = 0; i < 1000000; i++)
    {
        mystd::mycin >> x;
        sum += x;
    }
    auto end = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);
    std::cout << "Elapsed time: " << elapsed.count() << " nanoseconds\n";
    mystd::mycin.print_stats();
    std::cout << "sum = " << sum << "\n";
}