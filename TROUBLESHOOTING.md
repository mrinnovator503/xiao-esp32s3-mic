# Troubleshooting Guide - XIAO ESP32S3 Mic

## Timeline of Issues & Solutions

This document chronicles every problem encountered and how it was solved.

---

## Issue #1: Microphone Always Shows Maximum (50)

### Symptom
- Web page always shows level 50 (max)
- Serial shows raw values around 20,000
- No variation with sound

### Root Cause
I2S microphone outputs samples with DC offset ~20,000 (of 32,768 max for 16-bit). Direct scaling always hits max:
```
level = (20000 * 50) / 32768 = 30.5 → always high!
```

### Solution
Subtract baseline before scaling:
```cpp
int baseline = 19500;
int signal = avg - baseline;
level = signal / 40;  // Scale small range (0-2000) to 0-50
```

---

## Issue #2: Binary 0/50 Behavior

### Symptom
- Shows only 0 or 50, no middle values
- Occasional 24, but mostly extremes

### Root Cause
Aggressive scaling divisor + no baseline subtraction

### Solution
- Use baseline subtraction
- Linear scaling from actual signal range

---

## Issue #3: Upload Fails - Port Busy

### Symptom
```
Error: Could not open /dev/cu.usbmodem14101, the port is busy
```

### Root Cause
Serial monitor or other process holding serial port

### Solution
```bash
# Kill processes holding port
lsof /dev/cu.usbmodem14101 2>/dev/null | awk 'NR>1 {print $2}' | xargs kill -9 2>/dev/null
sleep 2
# Upload again
arduino-cli upload ...
```

---

## Issue #4: Old Code Persists After Upload

### Symptom
- Upload succeeds (shows "Wrote 917888 bytes")
- Serial still shows old "=== MIC TEST ===" message
- New code "STARTING v5" never appears

### Root Cause
**Arduino IDE running in background** - its daemon re-uploads old cached code

### Solution
```bash
# FORCE KILL all Arduino processes
pkill -9 -f arduino
pkill -9 -f cli
sleep 3
# Then upload
arduino-cli upload ...
```

---

## Issue #5: I2S Read Returns 0 Bytes

### Symptom
```
BYTES=0  // No data read!
Level always 0
```

### Root Cause
Incorrect I2S mode - using `I2S_MODE_PDM` instead of standard I2S

### Solution
```cpp
// WRONG:
.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM)

// RIGHT:
.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX)  // NO PDM flag!
```

---

## Issue #6: Erase Flash Required

### Symptom
- Even after killing Arduino IDE
- Old code persists

### Root Cause
Flash has corrupted state from multiple uploads

### Solution
```bash
# Completely erase flash
esptool --chip esp32s3 --port /dev/cu.usbmodem14101 erase_flash

# Re-upload
arduino-cli upload ...
```

---

## Issue #7: Wrong Pin Configuration

### Symptom
- I2S initialized but no data
- BYTES=0 constantly

### Root Cause
Wrong pin assignment (tried -1 for BCK, assuming PDM)

### Solution
```cpp
// WRONG (PDM assumption):
.bck_io_num = -1,  // No BCK for PDM

// RIGHT (I2S):
.bck_io_num = 42,  // BCK is needed for I2S!
.ws_io_num = 40,
.data_in_num = 41
```

---

## Debug Output Guide

### What to Print

```cpp
Serial.print("BYTES="); Serial.println(bytes);  // Should be >0
Serial.print("AVG="); Serial.print(avg);        // Should be ~20,000
Serial.print("SIG="); Serial.print(signal);     // Should vary 0-2000
Serial.print(" LVL="); Serial.println(level);   // Should be 0-50
```

### Expected Values When Working

| State | BYTES | AVG | SIG | LVL |
|-------|-------|-----|-----|-----|
| Silence | 256 | ~19,500 | 0-200 | 0-5 |
| Talking | 256 | ~20,000-20,500 | 500-1000 | 12-25 |
| Loud | 256 | ~21,000 | 1500-2000 | 35-50 |

---

## Quick Fix Checklist

If mic not working:

1. ✅ **Check Serial** - does it show "BYTES=0" or real values?
2. ✅ **Kill Arduino IDE** - `pkill -9 -f arduino`
3. ✅ **Erase Flash** - if uploads seem to fail
4. ✅ **Check I2S Config** - NO `I2S_MODE_PDM`
5. ✅ **Verify Pins** - BCK=42, WS=40, DATA=41
6. ✅ **Baseline Subtraction** - must subtract ~19,500

---

## Commands Reference

### Kill Port
```bash
lsof /dev/cu.usbmodem14101 2>/dev/null | awk 'NR>1 {print $2}' | xargs kill -9 2>/dev/null
```

### Kill Arduino IDE
```bash
pkill -9 -f arduino
pkill -9 -f cli
```

### Erase Flash
```bash
/Users/psadithyan/Library/Arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool \
  --chip esp32s3 --port /dev/cu.usbmodem14101 --baud 921600 erase_flash
```

### Compile + Upload
```bash
arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi
arduino-cli upload -p /dev/cu.usbmodem14101 --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi --input-file build/esp32.esp32.XIAO_ESP32S3/xiao-esp32s3-mic.ino.bin
```

---

## Hardware Verification

### Test I2S is Working

1. Upload code with known test value
2. Check Serial shows `BYTES=256` (non-zero)
3. Test with multimeter: GPIO42, GPIO40 should have clock signals (if scope available)

### Physical Mic Connection

The XIAO ESP32S3 Sense has **onboard mic** - no external wiring needed.

**Pins used internally:**
- GPIO 42: BCK (clock)
- GPIO 40: WS (LR select)
- GPIO 41: DATA (output)
- 3.3V: Mic power