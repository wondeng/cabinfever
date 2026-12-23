#include "bus.h"
#include <algorithm>
#include <deque>
#include <stdexcept>
#ifndef __EMSCRIPTEN__
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#ifdef __linux__
#include <linux/can.h>
#include <net/if.h>
#endif

namespace {
class PairedBus : public Bus {
    using Queue = std::shared_ptr<std::deque<CanFrame>>;
    Queue in_, out_;
public:
    PairedBus(Queue in, Queue out) : in_(std::move(in)), out_(std::move(out)) {}
    void send(const CanFrame& f) override {
        if (out_->size() > 1000) out_->pop_front();   // nobody is reading
        out_->push_back(f);
    }
    bool receive(CanFrame& f) override {
        if (in_->empty()) return false;
        f = in_->front();
        in_->pop_front();
        return true;
    }
};
#ifndef __EMSCRIPTEN__
struct Socket {
    int fd;
    explicit Socket(int f) : fd(f) {
        if (fd < 0) throw std::runtime_error("could not open a socket");
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    }
    ~Socket() { close(fd); }
    Socket(const Socket&) = delete;
};
sockaddr_in local(int port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return a;
}

class LocalBus : public Bus {
    Socket s_{socket(AF_INET, SOCK_DGRAM, 0)};
    sockaddr_in other_;
public:
    LocalBus(int mine, int other) : other_(local(other)) {
        const sockaddr_in me = local(mine);
        if (bind(s_.fd, reinterpret_cast<const sockaddr*>(&me), sizeof me) < 0)
            throw std::runtime_error("port " + std::to_string(mine) + " is busy. Is this program already running?");
    }
    void send(const CanFrame& f) override {
        uint8_t b[12] = {uint8_t(f.id >> 24), uint8_t(f.id >> 16), uint8_t(f.id >> 8), uint8_t(f.id)};
        std::copy(f.data.begin(), f.data.end(), b + 4);
        // Like a real bus: if nobody is listening, the frame is simply gone.
        (void)!sendto(s_.fd, b, sizeof b, 0, reinterpret_cast<const sockaddr*>(&other_), sizeof other_);
    }
    bool receive(CanFrame& f) override {
        uint8_t b[12];
        while (true) {
            const ssize_t n = recv(s_.fd, b, sizeof b, 0);
            if (n < 0) return false;
            if (n != sizeof b) continue;
            f.id = uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
            std::copy(b + 4, b + 12, f.data.begin());
            return true;
        }
    }
};

#ifdef __linux__
class SocketCanBus : public Bus {
    Socket s_{socket(PF_CAN, SOCK_RAW, CAN_RAW)};
public:
    explicit SocketCanBus(const std::string& n) {
        sockaddr_can a{};
        a.can_family = AF_CAN;
        a.can_ifindex = int(if_nametoindex(n.c_str()));
        if (!a.can_ifindex || bind(s_.fd, reinterpret_cast<sockaddr*>(&a), sizeof a) < 0)
            throw std::runtime_error("no CAN interface called " + n);
    }
    void send(const CanFrame& f) override {
        can_frame c{};
        c.can_id = f.id;
        c.can_dlc = 8;
        std::copy(f.data.begin(), f.data.end(), c.data);
        (void)!write(s_.fd, &c, sizeof c);
    }
    bool receive(CanFrame& f) override {
        can_frame c{};
        while (read(s_.fd, &c, sizeof c) == sizeof c) {
            if (c.can_dlc != 8) continue;
            f.id = c.can_id & CAN_SFF_MASK;
            std::copy(c.data, c.data + 8, f.data.begin());
            return true;
        }
        return false;
    }
};
#endif
#endif
}

std::pair<std::unique_ptr<Bus>, std::unique_ptr<Bus>> openPair() {
    auto a = std::make_shared<std::deque<CanFrame>>(), b = std::make_shared<std::deque<CanFrame>>();
    return {std::make_unique<PairedBus>(a, b), std::make_unique<PairedBus>(b, a)};
}
#ifndef __EMSCRIPTEN__
std::unique_ptr<Bus> openLocalBus(int m, int o) { return std::make_unique<LocalBus>(m, o); }
std::unique_ptr<Bus> openSocketCan(const std::string& n) {
#ifdef __linux__
    return std::make_unique<SocketCanBus>(n);
#else
    throw std::runtime_error("SocketCAN needs Linux, so " + n + " is not available here");
#endif
}
std::unique_ptr<Bus> openBus(const std::string& can, bool isScreen) {
    if (!can.empty()) return openSocketCan(can);
    return isScreen ? openLocalBus(47002, 47001) : openLocalBus(47001, 47002);
}
#endif
