#ifndef CONTROL_INTERFACE_H
#define CONTROL_INTERFACE_H

class ControlInterface {
public:
    virtual ~ControlInterface() {}
    virtual void begin() = 0;
    virtual void processControl() = 0;
    virtual void handleInput(const char* data) = 0;
};

#endif