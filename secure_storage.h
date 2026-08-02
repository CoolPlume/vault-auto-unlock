#pragma once

#include <cstddef>
#include <filesystem>
#include <limits>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>

namespace opa {

// Move-only memory for secrets. Every allocated element is overwritten before
// the allocation is released.
template <typename T>
class SecureBuffer final {
    static_assert(std::is_trivially_copyable_v<T>);

public:
    SecureBuffer() noexcept = default;
    explicit SecureBuffer(std::size_t size) noexcept { allocate(size); }

    SecureBuffer(const SecureBuffer&) = delete;
    SecureBuffer& operator=(const SecureBuffer&) = delete;

    SecureBuffer(SecureBuffer&& other) noexcept { take_from(other); }
    SecureBuffer& operator=(SecureBuffer&& other) noexcept {
        if (this != &other) {
            reset();
            take_from(other);
        }
        return *this;
    }

    ~SecureBuffer() noexcept { reset(); }

    [[nodiscard]] bool allocate(
        std::size_t size,
        std::size_t optional_extra_elements = 0) noexcept {
        reset();
        if (optional_extra_elements >
            (std::numeric_limits<std::size_t>::max)() - size) {
            return false;
        }
        const std::size_t capacity = size + optional_extra_elements;
        if (capacity == 0) {
            return true;
        }
        if (capacity >
            (std::numeric_limits<std::size_t>::max)() / sizeof(T)) {
            return false;
        }

        data_ = new (std::nothrow) T[capacity]{};
        if (data_ == nullptr) {
            return false;
        }
        size_ = size;
        capacity_ = capacity;
        return true;
    }

    void reset() noexcept {
        if (data_ != nullptr) {
            volatile unsigned char* bytes =
                reinterpret_cast<volatile unsigned char*>(data_);
            for (std::size_t index = 0;
                 index < capacity_ * sizeof(T); ++index) {
                bytes[index] = 0;
            }
            delete[] data_;
        }
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }

    [[nodiscard]] T* data() noexcept { return data_; }
    [[nodiscard]] const T* data() const noexcept { return data_; }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
    explicit operator bool() const noexcept { return data_ != nullptr; }

    T& operator[](std::size_t index) noexcept { return data_[index]; }
    const T& operator[](std::size_t index) const noexcept {
        return data_[index];
    }

private:
    void take_from(SecureBuffer& other) noexcept {
        data_ = std::exchange(other.data_, nullptr);
        size_ = std::exchange(other.size_, 0);
        capacity_ = std::exchange(other.capacity_, 0);
    }

    T* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
};

[[nodiscard]] std::filesystem::path StorageDirectory();
[[nodiscard]] std::filesystem::path CredentialPath();
[[nodiscard]] std::filesystem::path StatusPath();

[[nodiscard]] bool EnsureStorageDirectory();
[[nodiscard]] bool CredentialExists();

void WriteStatus(std::string_view status);
void WriteStatus(std::wstring_view status);

// The stored password is UTF-8 text. On success, out has one additional
// zeroed byte after out.size().
[[nodiscard]] bool LoadCredential(SecureBuffer<char>& out);
[[nodiscard]] bool SaveCredential(const char* password, std::size_t length);

// 0 = saved, 2 = cancelled, 3 = input or file error.
int RunSetupDialog();

}  // namespace opa
