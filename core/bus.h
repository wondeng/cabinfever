#pragma once
#include <memory>
#include <string>
#include <utility>
#include "protocol.h"

class Bus {
public:
    virtual ~Bus() = default;
    virtual void send(const CanFrame& f) = 0;
    virtual bool receive(CanFrame& f) = 0;   // never blocks, false when empty
};

// Carries CAN frames between two programs on this computer (Mac or Linux).
std::unique_ptr<Bus> openLocalBus(int myPort, int otherPort);
// Two connected ends inside one program, used by the browser version.
std::pair<std::unique_ptr<Bus>, std::unique_ptr<Bus>> openPair();
// Linux only: a real or virtual CAN interface such as vcan0.
std::unique_ptr<Bus> openSocketCan(const std::string& interfaceName);
// Uses SocketCAN if a name is given, otherwise the local bus.
std::unique_ptr<Bus> openBus(const std::string& canName, bool isScreen);
