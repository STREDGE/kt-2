#include "net.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>

std::string NetAddr::str() const {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", (ip >> 24) & 255, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return buf;
}

bool parseAddr(const std::string& text, uint16_t defaultPort, NetAddr& out) {
    unsigned a, b, c, d, port = defaultPort;
    int n = std::sscanf(text.c_str(), "%u.%u.%u.%u:%u", &a, &b, &c, &d, &port);
    if (n < 4 || a > 255 || b > 255 || c > 255 || d > 255 || port > 65535) return false;
    out.ip = (a << 24) | (b << 16) | (c << 8) | d;
    out.port = uint16_t(port);
    return true;
}

std::vector<std::string> localAddresses() {
    std::vector<std::string> out;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return out;
    for (ifaddrs* it = list; it; it = it->ifa_next) {
        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET) continue;
        uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(it->ifa_addr)->sin_addr.s_addr);
        if ((ip >> 24) == 127) continue;
        NetAddr a;
        a.ip = ip;
        out.push_back(a.str());
    }
    freeifaddrs(list);
    return out;
}

bool UdpSocket::open(uint16_t port) {
    close();
    fd_ = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd_ < 0) return false;
    int yes = 1;
    setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in sa{};
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_ANY);
    sa.sin_port = htons(port);
    if (bind(fd_, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) != 0) {
        close();
        return false;
    }
    fcntl(fd_, F_SETFL, fcntl(fd_, F_GETFL, 0) | O_NONBLOCK);
    return true;
}

void UdpSocket::close() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
}

bool UdpSocket::send(const NetAddr& to, const void* data, int len) {
    if (fd_ < 0) return false;
    sockaddr_in sa{};
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(to.ip);
    sa.sin_port = htons(to.port);
    return sendto(fd_, data, size_t(len), 0, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) == len;
}

int UdpSocket::recv(NetAddr& from, void* buf, int cap) {
    if (fd_ < 0) return -1;
    sockaddr_in sa{};
    socklen_t sl = sizeof(sa);
    ssize_t r = recvfrom(fd_, buf, size_t(cap), 0, reinterpret_cast<sockaddr*>(&sa), &sl);
    if (r < 0) return -1;
    from.ip = ntohl(sa.sin_addr.s_addr);
    from.port = ntohs(sa.sin_port);
    return int(r);
}
