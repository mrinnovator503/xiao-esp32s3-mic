# XIAO ESP32S3 Sense Microphone Level Meter

A real-time audio level visualization web server for the Seeed Studio XIAO ESP32S3 Sense board using its onboard PDM/I2S microphone.

![Status](https://img.shields.io/badge/status-working-success)
![Board](https://img.shields.io/badge/board-XIAO%20ESP32S3%20Sense-blue)
![Interface](https://img.shields.io/badge/interface-web%20server-orange)

---

## 🎯 Quick Start

### Hardware Required
- **XIAO ESP32S3 Sense** board (has onboard microphone)
- USB-C cable
- Computer with Arduino IDE or arduino-cli

### Software Required
- Arduino ESP32 core v3.3.x or later
- arduino-cli (optional, recommended for CLI workflow)

### Installation Steps

0. **Add your Wi-Fi details**
   ```bash
   cp secrets.h.example secrets.h   # then edit WIFI_SSID and WIFI_PASSWORD (secrets.h is git-ignored)
   ```

1. **Install Arduino ESP32 Core**
   ```bash
   # Using arduino-cli
   arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package/package_index.json
   arduino-cli core install esp32:esp32
   ```

2. **Upload the Code**
   ```bash
   # First compile
   cd xiao-esp32s3-mic
   arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi

   # Erase flash (important if you had previous code)
   arduino-cli burn bootloader -p /dev/cu.usbmodem14101 --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi

   # Upload
   arduino-cli upload -p /dev/cu.usbmodem14101 --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi --input-file build/esp32.esp32.XIAO_ESP32S3/xiao-esp32s3-mic.ino.bin
   ```

3. **Open Serial Monitor** (115200 baud)
   - Note the IP address (e.g., `10.62.145.34`)

4. **Open Web Interface**
   - Navigate to `http://[YOUR_IP]/`
   - Watch the bar graph respond to sound!

---

## 🔧 Hardware Details

### XIAO ESP32S3 Sense Microphone

The board has an **onboard MEMS microphone** connected to these GPIO pins:

| Pin | GPIO | Function | Description |
|-----|------|----------|-------------|
| BCK | 42   | Bit Clock | I2S clock line |
| WS  | 40   | Word Select | I2S left/right channel select |
| DATA | 41  | Data Out | PDM microphone data output |
| PWR | -    | 3.3V      | Mic power (always on) |

### Important Notes
- **This is NOT a PDM-only configuration** - the mic uses I2S protocol
- Many online examples incorrectly use `I2S_MODE_PDM` - this DOES NOT work
- The working config uses **standard I2S mode** (see code below)

---

## 💻 Working Code

### Final Working Configuration

```cpp
// I2S config - THIS WORKS (PDM mode does NOT work)
i2s_config_t cfg = {
  .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),  // NO I2S_MODE_PDM!
  .sample_rate = 44100,
  .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
  .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
  .communication_format = I2S_COMM_FORMAT_STAND_I2S,
  .intr_alloc_flags = 0,
  .dma_buf_count = 4,
  .dma_buf_len = 128,
  .use_apll = false,
  .tx_desc_auto_clear = false,
  .fixed_mclk = 0
};

i2s_pin_config_t pin = {
  .bck_io_num = 42,     // Bit Clock
  .ws_io_num = 40,      // Word Select (LRCLK)
  .data_out_num = -1,   // No output (mic is input only)
  .data_in_num = 41     // Data In
};
```

### Signal Processing Logic

The microphone outputs a **baseline DC offset** around 20,000 (out of 32,768 for 16-bit). The actual audio signal is the **variation** from this baseline:

```cpp
// Baseline is ~19,500-20,500 in silence
int baseline = 19500;
int signal = avg - baseline;  // Subtract baseline
if (signal < 0) signal = 0;

// Scale 0-2000 range to 0-50 (40 per level)
int level = signal / 40;
if (level > 50) level = 50;
```

**Why this is needed:**
- Raw values: 19,500 - 21,000 (range of ~1,500)
- Without baseline subtraction: everything maps to 50 (max)
- With baseline: maps to 0-50 based on actual sound

---

## 🚨 Troubleshooting Guide

### Common Issues & Solutions

### 1. Serial shows "BYTES=0"
**Problem:** `i2s_read()` returns no data

**Causes:**
- I2S not initialized properly
- Wrong I2S mode (PDM vs I2S)
- DMA buffer too small
- I2S driver not started

**Solutions:**
- ✅ Use `I2S_MODE_MASTER | I2S_MODE_RX` (NOT PDM mode)
- ✅ Set `dma_buf_count = 4`, `dma_buf_len = 128`
- ✅ Check pins: BCK=42, WS=40, DATA=41

### 2. Always shows MAX value (50)
**Problem:** Level always at 50, never changes

**Cause:** I2S samples are ~20,000 baseline, scaling directly to 50

**Solution:**
```cpp
// WRONG:
level = (avg * 50) / 32768;  // Always 50 because avg ~20,000

// RIGHT:
int signal = avg - 19500;  // Subtract baseline first
level = signal / 40;        // Then scale small range
```

### 3. Binary 0/50 behavior (no middle values)
**Problem:** Only shows 0 or 50, nothing in between

**Cause:** Scaling divisor too aggressive

**Solution:** Use proper baseline subtraction + linear scaling

### 4. Arduino IDE keeps overriding uploads
**Problem:** Old code keeps running after upload

**Cause:** Arduino IDE has background process re-uploading old code

**Solution:**
```bash
# Quit Arduino IDE completely
pkill -9 -f arduino
# Then upload with arduino-cli
```

### 5. Upload fails "port busy"
**Problem:** Could not open /dev/cu.usbmodem14101

**Solution:**
```bash
# Kill processes holding the port
lsof /dev/cu.usbmodem14101 | awk 'NR>1 {print $2}' | xargs kill -9
# Wait for port to release
sleep 3
# Upload again
arduino-cli upload ...
```

### 6. Erase Flash Required
**Problem:** Old code persists despite new upload

**Solution:**
```bash
# Erase entire flash
/Users/psadithyan/Library/Arduino15/packages/esp32/tools/esptool_py/5.1.0/esptool \
  --chip esp32s3 --port /dev/cu.usbmodem14101 --baud 921600 erase_flash

# Then upload
arduino-cli upload ...
```

---

## ❌ What DIDN'T Work (Lessons Learned)

### Attempted Approaches That Failed

#### 1. PDM Mode Configuration
```cpp
// THIS DOES NOT WORK:
.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM)
```
**Why:** Despite the mic being called "PDM", the XIAO ESP32S3 Sense uses **standard I2S** protocol.

#### 2. Direct Scaling Without Baseline
```cpp
// THIS DOES NOT WORK:
level = (avg * 50) / 32768;
```
**Why:** I2S mic has ~20,000 DC offset, always maxes at 50.

#### 3. Small DMA Buffers
```cpp
// THIS DIDN'T WORK:
.dma_buf_count = 2,
.dma_buf_len = 64
```
**Why:** Too small - got inconsistent reads. 4 buffers × 128 samples works reliably.

#### 4. Complex Averaging/Smoothing Algorithms
```cpp
// UNNECESSARY:
float smoothedLevel = 0;
smoothedLevel = smoothedLevel * 0.7 + newLevel * 0.3;
```
**Why:** The raw signal already has natural variation. Baseline subtraction is enough.

#### 5. Arduino IDE Auto-Upload
**Problem:** Arduino IDE was silently re-uploading old code in background.
**Solution:** Quit IDE completely, use arduino-cli only.

---

## ✅ What Worked (Final Solution)

### Key Breakthroughs

1. **I2S Mode (not PDM):** Use `I2S_MODE_MASTER | I2S_MODE_RX` without PDM flag
2. **Correct Pins:** BCK=42, WS=40, DATA=41
3. **Baseline Subtraction:** Remove 19,500 DC offset before scaling
4. **Linear Scaling:** Divide small range (0-2000) by 40 for 0-50 output
5. **Erase Flash:** Clear old code when uploads seemed to fail
6. **Kill Arduino IDE:** Background process was overriding uploads

---

## 📊 Expected Serial Output

When working correctly:

```
MIC FINAL v1
....
WIFI OK
I2S init done
10.62.145.34
AVG=20463 SIG=963 LVL=24
AVG=20643 SIG=1143 LVL=28
AVG=20162 SIG=662 LVL=16
```

**Interpretation:**
- `AVG`: Raw microphone average (~20,000 baseline)
- `SIG`: Signal after baseline subtraction (varies with sound)
- `LVL`: Final level 0-50

---

## 🎨 Web Interface

The web page shows:
- Real-time numerical level (0-50)
- Visual bar graph (height = level)
- Auto-refreshes every 100ms

**HTML endpoint:** `http://[IP]/`
**Raw level API:** `http://[IP]/l`

---

## 🔒 Security Notes

- Web server has **no authentication** - only for local network use
- **Do not expose** to internet
- Changes **WiFi credentials** in code - update for your network

---

## 📝 License

MIT License - Feel free to use, modify, and share!

---

## 🤝 Credits

Created after extensive debugging of XIAO ESP32S3 Sense microphone I2S configuration.

**Key insight:** Despite being called "PDM microphone", it uses standard I2S protocol on this board.
---

## 📷 Camera Mode (Separate Project)

For camera web server functionality, use the Seeed Studio CameraWebServer example:

**Location:**
```
/tmp/SeeedStudio-XIAO-ESP32S3-Sense-camera/CameraWebServer_for_esp-arduino_3.0.x/
```

**Camera Pin Configuration (XIAO_ESP32S3):**
```cpp
#define PWDN_GPIO_NUM     -1
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM     10
#define SIOD_GPIO_NUM     40  // I2C Data
#define SIOC_GPIO_NUM     39  // I2C Clock

#define Y9_GPIO_NUM       48
#define Y8_GPIO_NUM       11
#define Y7_GPIO_NUM       12
#define Y6_GPIO_NUM       14
#define Y5_GPIO_NUM       16
#define Y4_GPIO_NUM       18
#define Y3_GPIO_NUM       17
#define Y2_GPIO_NUM       15
#define VSYNC_GPIO_NUM    38
#define HREF_GPIO_NUM     47
#define PCLK_GPIO_NUM     13
```

**Requirements:**
- ESP Arduino 3.0.x (NOT 2.0.x)
- PSRAM enabled: `PSRAM=opi`
- Board: XIAO_ESP32S3

**Note:** ESP Arduino 3.0.7+ has breaking changes - use 3.0.6 or earlier.

---

## 🔌 Standalone XIAO ESP32S3 Usage

### Basic Setup (No Sensors)

**GPIO Available:**
- GPIO 0-21: General purpose
- GPIO 33-48: General purpose
- GPIO 42,40,41: I2S mic (Sense only)
- GPIO 38-48: Camera (Sense only)

**Power Options:**
- USB-C: 5V input
- Battery: LiPo via solder pads
- 3.3V output pin for sensors

**Programming:**
1. Install ESP32 board package in Arduino IDE
2. Select board: "XIAO ESP32S3"
3. Enable PSRAM: `PSRAM=opi`
4. Upload via USB-C

**Common Peripherals:**
| Component | GPIO Pins | Notes |
|-----------|-----------|-------|
| LED (built-in) | 21 | Can control |
| Button (built-in) | 0 | BOOT pin |
| I2S Mic (Sense) | 42,40,41 | Onboard |
| Camera (Sense) | 38-48,10-18 | 10 pins |
| I2C | Any SDA/SCL | Use 40/39 for Sense |

---

## 🎤 Mic vs Camera - Can They Work Together?

**Yes, but with limitations:**

### Pin Overlap Analysis
| Function | Mic Pins | Camera Pins | Conflict? |
|----------|----------|-------------|-----------|
| Data | 41 (I2S) | 48,11-18 | No |
| Clock | 40 (I2S) | 39 (I2C) | No |
| BCK | 42 | 40 (CAM PCLK) | YES ⚠️ |
| Power | 3.3V (always) | 3.3V | No |

**Issue:** Mic uses GPIO42 for BCK, but Camera needs GPIO40 for PCLK (Pixel Clock).

**Solution:** Time-multiplexing - use one at a time, not simultaneously.

### Recommended Approach
1. **Mic-only mode:** I2S mic on 42,40,41
2. **Camera-only mode:** Camera on 38-48, 10-18
3. **Switch between modes:** Reconfigure pins at runtime

**Code example:**
```cpp
// Stop I2S mic
i2s_driver_uninstall(I2S_NUM_0);

// Start camera
camera_config_t config = {
  .pin_pwdn = -1,
  .pin_reset = -1,
  .pin_xclk = 10,
  // ... etc
};
esp_err_t err = camera_probe(&config, &camera);
```

---

## 📚 All Projects Summary

### Project 1: Mic Level Meter (This Repo)
**Files:** `xiao-esp32s3-mic.in`
**Purpose:** Real-time audio level visualization
**Key Tech:** I2S microphone, WebServer, baseline subtraction
**Status:** ✅ WORKING

### Project 2: Camera Web Server (Previous)
**Location:** `/tmp/SeeedStudio-XIAO-ESP32S3-Sense-camera/`
**Purpose:** Live camera streaming via web browser
**Key Tech:** ESP32-CAM library, PSRAM, HTTP streaming
**Status:** ✅ WORKING (tested earlier)

### Combined Workflow
1. Upload Mic code → Test audio levels
2. Upload Camera code → Test video streaming
3. Cannot run both simultaneously (pin conflict)
4. Switch by re-uploading desired firmware
