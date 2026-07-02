#ifndef MODBUS_RECEIVER_HPP
#define MODBUS_RECEIVER_HPP

#include <Arduino.h>
#include <HardwareSerial.h>

class ModbusReceiver {
public:
    ModbusReceiver();
    void begin(int rxPin, int txPin);
    void stop();
    
    // New methods for requesting data
    bool requestHoldingRegisters(uint8_t deviceId, uint16_t startAddress, uint16_t quantity);
    bool requestInputRegisters(uint8_t deviceId, uint16_t startAddress, uint16_t quantity);
    bool requestCoils(uint8_t deviceId, uint16_t startAddress, uint16_t quantity);
    void handleData();
    void requestHoldingRegistersMulti(uint8_t deviceId, uint16_t startAddress, uint16_t quantity);

    int readData(uint8_t* buffer);
    bool dataReady;

private:
    HardwareSerial modbusSerial;
    uint8_t buffer[256];
    size_t bufferIndex;
    unsigned long lastByteTime;
    bool frameComplete;
    size_t bufferSize;
    int quantity;
    int combinedBufferIndex;
    
    void processFrame();
    uint16_t calculateCRC(uint8_t* data, size_t length);
    bool validateFrame();
    void parseFrame();
    void sendModbusRequest(uint8_t* request, size_t length);
    void buildReadRequest(uint8_t deviceId, uint8_t functionCode, uint16_t startAddress, uint16_t quantity, uint8_t* buffer);
    void printHex(uint8_t value);
};

#endif // MODBUS_RECEIVER_HPP