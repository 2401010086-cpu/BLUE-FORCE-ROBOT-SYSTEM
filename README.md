# BLUE-FORCE-ROBOT-SYSTEM
ESP32-based IoT robot control system with ESP32-CAM live monitoring.
# BLUE FORCE ROBOT SYSTEM

## Project Description
BLUE FORCE is an IoT-based robot system developed using ESP32 and ESP32-CAM. The system provides robot movement control, sensor monitoring, data logging, and real-time camera monitoring through a local Wi-Fi connection.

## Project Components

### 1. ESP32 Main Controller
The main ESP32 program handles:
- DC motor movement control
- Gripper and lift servo control
- Temperature monitoring using MLX90614
- Real-time clock using DS3231
- Data logging using MicroSD
- OLED display monitoring
- Firebase and Ubidots integration

### 2. ESP32-CAM
The ESP32-CAM program provides:
- Live video streaming
- Local Wi-Fi Access Point
- Camera brightness adjustment
- Flash LED control
- Web-based camera monitoring

## Repository Structure
- `ESP32_MAIN/` – Main robot controller source code
- `ESP32_CAM/` – Camera monitoring source code

## Development Tools
- Arduino IDE
- ESP32 Development Board
- ESP32-CAM AI Thinker
- Arduino libraries required by the project

## Installation
1. Download or clone this repository.
2. Open the required `.ino` file using Arduino IDE.
3. Install the required libraries.
4. Select the appropriate ESP32 board and COM port.
5. Configure the required Wi-Fi and service credentials securely.
6. Upload the program to the corresponding board.

## Project
**BLUE FORCE ROBOT SYSTEM**

Source code is provided for academic documentation and project development purposes.
