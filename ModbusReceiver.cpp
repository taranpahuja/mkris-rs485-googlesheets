#include "ModbusReceiver.hpp"

// Constructor
ModbusReceiver::ModbusReceiver() : modbusSerial(2), bufferIndex(0), lastByteTime(0), frameComplete(false), dataReady(false), combinedBufferIndex(0) {}

// Initialize UART and Modbus
void ModbusReceiver::begin(int rxPin, int txPin) {
    // CRITICAL FIX: The 'true' at the end inverts the UART signal to counter the optocoupler
    modbusSerial.begin(9600, SERIAL_8N1, rxPin, txPin); 
    Serial.print("Modbus Receiver initialized on pins ");
    Serial.print(rxPin);
    Serial.print("(RX) and ");
    Serial.print(txPin);
    Serial.println("(TX) [Hardware Inversion Enabled]");
    bufferIndex = 0;
    frameComplete = false;
}

void ModbusReceiver::stop() {
    modbusSerial.end();
    Serial.println("Modbus Receiver stopped.");
}

// Handle incoming data
void ModbusReceiver::handleData() {
    // delay(200); removed to prevent timing issues
    
    while (modbusSerial.available()) {
        uint8_t byte = modbusSerial.read();
        
        // If this is the first byte or we've been idle, start a new frame
        if (bufferIndex == 0) {
            // Serial.println("Starting new frame " + String(bufferIndex) + " time elapsed: " + String(millis() - lastByteTime));
            bufferIndex = 0;
            frameComplete = false;
        }
        
        // Add byte to buffer
        if (bufferIndex < sizeof(buffer)) {
            buffer[bufferIndex++] = byte;
            lastByteTime = millis();
        }
    }
    
    // Check if frame is complete (no new data for 50ms)
    if (bufferIndex > 0 && !frameComplete && (millis() - lastByteTime) > 50) {
        frameComplete = true;
        // Serial.println("Frame complete, processing...");
        processFrame();
    }
}

// Process complete Modbus frame
void ModbusReceiver::processFrame() {
    if (bufferIndex < 4) {
        Serial.println("Frame too short");
        bufferIndex = 0;
        frameComplete = false;
        return;
    }
    
    Serial.print("Received Modbus frame (");
    Serial.print(bufferIndex);
    Serial.print(" bytes): ");
    
    for (size_t i = 0; i < bufferIndex; i++) {
        printHex(buffer[i]);
        Serial.print(" ");
    }
    Serial.println();
    
    if (validateFrame()) {
        bufferSize = bufferIndex;
        // Serial.println("Frame is Ready for processing");
        dataReady = true;
    } else {
        Serial.println("CRC Error!");
    }
    
    bufferIndex = 0;
    frameComplete = false;
}

// Calculate CRC16 for Modbus
uint16_t ModbusReceiver::calculateCRC(uint8_t* data, size_t length) {
    uint16_t crc = 0xFFFF;
    
    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

int ModbusReceiver::readData(uint8_t* buffer) {
    if(!dataReady)
        return 0;

    // move data from class buffer to provided buffer
    for (size_t i = 0; i < bufferSize; i++) {
        buffer[i] = this->buffer[i];
    }
    dataReady = false; // Reset data ready flag

    return bufferSize; // Return number of bytes read
}

// Validate frame CRC
bool ModbusReceiver::validateFrame() {
    if (bufferIndex < 4) return false;
    
    uint16_t receivedCRC = (buffer[bufferIndex-1] << 8) | buffer[bufferIndex-2];
    uint16_t calculatedCRC = calculateCRC(buffer, bufferIndex - 2);
    
    return receivedCRC == calculatedCRC;
}

// Parse and display Modbus frame contents
void ModbusReceiver::parseFrame() {
    uint8_t slaveId = buffer[0];
    uint8_t functionCode = buffer[1];
    
    Serial.print("Slave ID: ");
    Serial.println(slaveId);
    Serial.print("Function Code: ");
    Serial.println(functionCode);
    
    switch (functionCode) {
        case 0x03: // Read Holding Registers Response
            if (bufferIndex >= 5) {
                uint8_t byteCount = buffer[2];
                Serial.print("Byte Count: ");
                Serial.println(byteCount);
                Serial.print("Register Values: ");
                for (int i = 0; i < byteCount; i += 2) {
                    if (i + 4 < bufferIndex) {
                        uint16_t regValue = (buffer[3 + i] << 8) | buffer[4 + i];
                        Serial.print(regValue);
                        Serial.print(" ");
                    }
                }
                Serial.println();
            }
            break;
            
        case 0x04: // Read Input Registers Response
            if (bufferIndex >= 5) {
                uint8_t byteCount = buffer[2];
                Serial.print("Input Register Byte Count: ");
                Serial.println(byteCount);
                Serial.println("Input Floats (address:value): ");
                for (int i = 0, regAddr = 0; i + 6 < bufferIndex && (i + 3) < byteCount; i += 4, regAddr += 2) {
                    uint8_t floatBytes[4];
                    floatBytes[0] = buffer[3 + i + 2];
                    floatBytes[1] = buffer[3 + i + 3];
                    floatBytes[2] = buffer[3 + i];
                    floatBytes[3] = buffer[3 + i + 1];
                    float value;
                    memcpy(&value, floatBytes, sizeof(float));
                    Serial.print("Reg ");
                    Serial.print(regAddr);
                    Serial.print(": ");
                    Serial.println(value, 6);
                }
            }
            break;
            
        default:
            Serial.print("Unknown/Unsupported Function Code: ");
            Serial.println(functionCode);
            break;
    }
    Serial.println("---");
}

// Helper function to print hex values
void ModbusReceiver::printHex(uint8_t value) {
    if (value < 16) Serial.print("0");
    Serial.print(value, HEX);
}

// Request holding registers from a specific device
bool ModbusReceiver::requestHoldingRegisters(uint8_t deviceId, uint16_t startAddress, uint16_t quantity) {
    uint8_t request[8];
    buildReadRequest(deviceId, 0x03, startAddress, quantity, request);
    sendModbusRequest(request, 8);
    // Serial.print("Requested holding registers from device ");
    // Serial.print(deviceId);
    // Serial.print(", address ");
    // Serial.print(startAddress);
    // Serial.print(", quantity ");
    // Serial.println(quantity);
    return true;
}

// Request input registers from a specific device
bool ModbusReceiver::requestInputRegisters(uint8_t deviceId, uint16_t startAddress, uint16_t quantity) {
    uint8_t request[8];
    buildReadRequest(deviceId, 0x04, startAddress, quantity, request);
    sendModbusRequest(request, 8);
    // Serial.print("Requested input registers from device ");
    // Serial.print(deviceId);
    // Serial.print(", address ");
    // Serial.print(startAddress);
    // Serial.print(", quantity ");
    // Serial.println(quantity);
    return true;
}

// Request coils from a specific device
bool ModbusReceiver::requestCoils(uint8_t deviceId, uint16_t startAddress, uint16_t quantity) {
    uint8_t request[8];
    buildReadRequest(deviceId, 0x01, startAddress, quantity, request);
    sendModbusRequest(request, 8);
    // Serial.print("Requested coils from device ");
    // Serial.print(deviceId);
    // Serial.print(", address ");
    // Serial.print(startAddress);
    // Serial.print(", quantity ");
    // Serial.println(quantity);
    return true;
}

// Build a Modbus read request
void ModbusReceiver::buildReadRequest(uint8_t deviceId, uint8_t functionCode, uint16_t startAddress, uint16_t quantity, uint8_t* buffer) {
    buffer[0] = deviceId;
    buffer[1] = functionCode;
    buffer[2] = (startAddress >> 8) & 0xFF;  // Start address high byte
    buffer[3] = startAddress & 0xFF;         // Start address low byte
    buffer[4] = (quantity >> 8) & 0xFF;      // Quantity high byte
    buffer[5] = quantity & 0xFF;             // Quantity low byte
    
    // Calculate and add CRC
    uint16_t crc = calculateCRC(buffer, 6);
    buffer[6] = crc & 0xFF;         // CRC low byte
    buffer[7] = (crc >> 8) & 0xFF;  // CRC high byte
}

// Send Modbus request over UART
void ModbusReceiver::sendModbusRequest(uint8_t* request, size_t length) {
    Serial.print("Sending request: ");
    for (size_t i = 0; i < length; i++) {
        printHex(request[i]);
        Serial.print(" ");
    }
    Serial.println();
    
    modbusSerial.write(request, length);
    modbusSerial.flush(); // Wait for transmission to complete
}

void ModbusReceiver::requestHoldingRegistersMulti(uint8_t deviceId, uint16_t startAddress, uint16_t quantity) {
    const uint16_t maxQty = 8;
    uint16_t remaining = quantity;
    uint16_t addr = startAddress;
    bufferIndex = 0; // Prepare to combine all responses
    uint8_t combinedBuffer[256]; // Temporary buffer to combine responses
    while (remaining > 0) {
        uint16_t thisQty = (remaining > maxQty) ? maxQty : remaining;
        uint8_t request[8];
        buildReadRequest(deviceId, 0x03, addr, thisQty, request);
        sendModbusRequest(request, 8);
        
        unsigned long startWait = millis();
        bool gotFrame = false;
        while (millis() - startWait < 500) { // 500ms timeout per chunk
            handleData();
            if (dataReady) {
                for (size_t i = 0; i < bufferSize; i++) {
                    if (addr == startAddress || i >= 3) {
                        combinedBuffer[combinedBufferIndex++] = buffer[i];
                    }
                }
                gotFrame = true;
                break;
            }
        }
        if (!gotFrame) {
            Serial.println("Timeout waiting for Modbus chunk");
            break;
        }
        addr += thisQty;
        remaining -= thisQty;
    }
    
    for (size_t i = 0; i < combinedBufferIndex; i++) {
        buffer[i] = combinedBuffer[i];
    }
    bufferIndex = combinedBufferIndex;
    bufferSize = combinedBufferIndex;
    dataReady = true;
    combinedBufferIndex = 0;
}