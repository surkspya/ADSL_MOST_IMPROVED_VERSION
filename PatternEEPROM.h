#ifndef PATTERN_EEPROM_H
#define PATTERN_EEPROM_H

#include <Arduino.h>
#include <EEPROM.h>

class PatternEEPROM {
public:
    PatternEEPROM(uint8_t rows = 3, uint8_t cols = 3) {
        this->rows = rows;
        this->cols = cols;
    }

    // Save 3x3 LED pattern to EEPROM
    void save(uint8_t pattern[3][3]) {
        for (uint8_t r = 0; r < rows; r++) {
            for (uint8_t c = 0; c < cols; c++) {
                uint16_t addr = r * cols + c; // address 0..8
                EEPROM.update(addr, pattern[r][c]);
            }
        }
    }

    // Load 3x3 LED pattern from EEPROM
    void load(uint8_t pattern[3][3]) {
        for (uint8_t r = 0; r < rows; r++) {
            for (uint8_t c = 0; c < cols; c++) {
                uint16_t addr = r * cols + c; // address 0..8
                pattern[r][c] = EEPROM.read(addr);
            }
        }
    }

    // Optional: clear EEPROM pattern
    void clear(uint8_t pattern[3][3]) {
        for (uint16_t addr = 0; addr < rows * cols; addr++) {
            EEPROM.update(addr, 0);
        }
    }

private:
    uint8_t rows;
    uint8_t cols;
};

#endif

