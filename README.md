📁 Project Structure
leak-detection/
├── esp8266.ino   ← Arduino firmware
├── server.js     ← Node.js backend
└── index.html    ← Web dashboard (served by server.js)

🖥️ Step 1 — Run the Server
bash# In your project folder:
npm init -y
npm install express

node server.js
Find your PC's local IP (needed for the .ino file):

Windows: ipconfig → look for IPv4 Address (e.g. 192.168.1.100)
Linux/Mac: ip addr or ifconfig

Then open http://localhost:3000 in your browser — the dashboard loads immediately.

🔧 Step 2 — Configure & Upload Arduino Code
Open esp8266.ino in Arduino IDE and edit the top three lines:
cppconst char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* SERVER_IP     = "192.168.1.100";   // ← your PC's IP
Arduino IDE Board Setup:

Add board URL in Preferences: http://arduino.esp8266.com/stable/package_esp8266com_index.json
Install ESP8266 via Boards Manager
Select NodeMCU 1.0 (ESP-12E Module)
Upload speed: 115200

Click Upload. Open Serial Monitor at 115200 baud to see live debug output.

🔌 Wiring Reference
ComponentNodeMCU PinGPIOFlow Sensor 1D5GPIO14Flow Sensor 2D6GPIO12Water LevelA0ADCRelay 1 (Main valve)D0GPIO16Relay 2 (Backup valve)D3GPIO0BuzzerD7GPIO13

Relay note: Most relay modules are active-LOW (LOW = ON). The code already handles this. If your relays are active-HIGH, swap RELAY_ON/RELAY_OFF in the .ino.


⚙️ How It Works

Leak detection: Every 2 seconds the ESP8266 counts pulses from both flow sensors. If |flow1 − flow2| > 10, a leak is declared. Both relays close (shutting valves) and the buzzer sounds.
Auto-reset: When flow normalises (difference drops back below threshold), valves reopen and buzzer stops.
HTTP POST hits POST /data every 2 seconds with JSON payload {flow1, flow2, level, leak}.
The dashboard polls GET /data every 2 seconds and shows a live sparkline chart of the last 2 minutes of flow data.