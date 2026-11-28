#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct NetAddr {
    uint32_t ip = 0;  // host byte order
    uint16_t port = 0;
    bool operator==(const NetAddr& o) const { return ip == o.ip && port == o.port; }
    std::string str() const;
};

bool parseAddr(const std::string& text, uint16_t defaultPort, NetAddr& out);
std::vector<std::string> localAddresses();

// Non-blocking UDP socket.
class UdpSocket {
public:
    ~UdpSocket() { close(); }
    bool open(uint16_t port);
    void close();
    bool isOpen() const { return fd_ >= 0; }
    bool send(const NetAddr& to, const void* data, int len);
    int recv(NetAddr& from, void* buf, int cap);

private:
    int fd_ = -1;
};

// Little helpers for packing packets.
struct Writer {
    std::vector<uint8_t> b;
    void u8(uint8_t v) { b.push_back(v); }
    void u16(uint16_t v) { u8(uint8_t(v)); u8(uint8_t(v >> 8)); }
    void u32(uint32_t v) { u16(uint16_t(v)); u16(uint16_t(v >> 16)); }
    void i16(int16_t v) { u16(uint16_t(v)); }
    void f32(float v) {
        uint32_t u;
        static_assert(sizeof(u) == sizeof(v), "float size");
        __builtin_memcpy(&u, &v, 4);
        u32(u);
    }
    void bytes(const std::vector<uint8_t>& v) { b.insert(b.end(), v.begin(), v.end()); }
};

struct Reader {
    const uint8_t* p;
    int n, i = 0;
    bool bad = false;
    Reader(const uint8_t* d, int len) : p(d), n(len) {}
    bool has(int k) {
        if (i + k > n) bad = true;
        return !bad;
    }
    uint8_t u8() { return has(1) ? p[i++] : 0; }
    uint16_t u16() { uint16_t a = u8(); return uint16_t(a | (u8() << 8)); }
    uint32_t u32() { uint32_t a = u16(); return a | (uint32_t(u16()) << 16); }
    int16_t i16() { return int16_t(u16()); }
    float f32() {
        uint32_t u = u32();
        float f;
        __builtin_memcpy(&f, &u, 4);
        return f;
    }
};
