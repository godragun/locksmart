#include <WiFi.h>
#include <WebServer.h>
#include <Keypad.h>
#include <EEPROM.h>

#define RELAY_PIN 4  // Relay control pin
#define EEPROM_SIZE 64

const byte ROWS = 4; // Four rows
const byte COLS = 4; // Four columns

// Adjusted row and column pins for your ESP32 wiring
byte rowPins[ROWS] = {13, 12, 14, 27};  // R1, R2, R3, R4
byte colPins[COLS] = {26, 25, 33, 32};  // C1, C2, C3, C4

// Corrected keypad layout to match your wiring
char keys[ROWS][COLS] = {
  {'D', 'C', 'B', 'A'},  // Row 1
  {'#', '0', '*', '3'},  // Row 2
  {'4', '5', '6', '2'},  // Row 3
  {'7', '8', '9', '1'}   // Row 4
};

// Create the Keypad object
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// WiFi AP settings
const char* ssid = "SmartLockAP";
const char* password = "";  // No password for free WiFi

// Web server
WebServer server(80);

// Lock state
bool locked = true;
unsigned long unlockTime = 0;
const unsigned long UNLOCK_DURATION = 5000;  // 5 seconds

// Keypad code input
String currentCode = "";
String virtualCode = "";
String PIN = "1234";  // Default PIN, will be loaded from EEPROM
String adminPassword = "admin123";  // Admin password for settings
bool wrongPinAttempt = false;
int wrongPinCount = 0;
const int MAX_WRONG_ATTEMPTS = 3;
unsigned long lockoutTime = 0;
const unsigned long LOCKOUT_DURATION = 30000;  // 30 seconds lockout

// EEPROM addresses
const int PIN_ADDR = 0;
const int ADMIN_PASS_ADDR = 20;

void setup() {
  Serial.begin(115200);
  
  // Initialize EEPROM
  EEPROM.begin(EEPROM_SIZE);
  
  // Load PIN from EEPROM
  loadSettings();
  
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // Start with lock CLOSED (locked)
  Serial.println("Advanced Solenoid Lock System Ready");

  // Setup WiFi Access Point
  WiFi.softAP(ssid, password);
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());

  // Setup web server routes
  server.on("/", handleRoot);
  server.on("/open", handleOpen);
  server.on("/close", handleClose);
  server.on("/checkstatus", handleCheckStatus);
  server.on("/virtualsubmit", handleVirtualSubmit);
  server.on("/keyboardsubmit", handleKeyboardSubmit);
  server.on("/setpin", handleSetPin);
  server.on("/getsettings", handleGetSettings);
  
  server.begin();
  Serial.println("Web server started. Connect to WiFi 'SmartLockAP' and visit http://192.168.4.1");
  Serial.println("System ready. Enter 4-digit PIN on keypad (# to submit, * to cancel).");
}

void loop() {
  server.handleClient();

  // Handle keypad input
  if (!isLockedOut()) {
    char key = keypad.getKey();
    if (key) {
      Serial.print("Key Pressed: ");
      Serial.println(key);

      if (key == '*') {
        currentCode = "";  // Cancel input
        wrongPinAttempt = false;
        Serial.println("Input cancelled.");
      } else if (key == '#') {
        if (currentCode.length() == 4) {
          Serial.print("Entered code: ");
          Serial.println(currentCode);
          if (currentCode == PIN && locked) {
            unlock();
            wrongPinCount = 0;
            wrongPinAttempt = false;
            Serial.println("PIN correct! Lock opened.");
          } else if (currentCode != PIN && locked) {
            wrongPinAttempt = true;
            wrongPinCount++;
            Serial.println("Wrong PIN! Attempt: " + String(wrongPinCount));
            if (wrongPinCount >= MAX_WRONG_ATTEMPTS) {
              lockoutTime = millis();
              Serial.println("Too many wrong attempts! Locked out for 30 seconds.");
            }
          } else {
            Serial.println("Already unlocked.");
          }
          currentCode = "";
        } else {
          Serial.println("Enter full 4-digit code.");
        }
      } else if (isdigit(key)) {  // Only accept digits
        currentCode += key;
        Serial.print("Current code: ");
        Serial.print(currentCode);
        Serial.print(" (length: ");
        Serial.print(currentCode.length());
        Serial.println(")");
        if (currentCode.length() > 4) {
          currentCode = currentCode.substring(currentCode.length() - 4);  // Keep last 4
        }
      }
    }
  }

  // Auto-relock after time limit
  if (!locked && (millis() - unlockTime > UNLOCK_DURATION)) {
    lock();
    Serial.println("Auto-relocked after time limit.");
  }
}

bool isLockedOut() {
  if (wrongPinCount >= MAX_WRONG_ATTEMPTS) {
    if (millis() - lockoutTime < LOCKOUT_DURATION) {
      return true;
    } else {
      wrongPinCount = 0;
      Serial.println("Lockout period ended.");
    }
  }
  return false;
}

void unlock() {
  digitalWrite(RELAY_PIN, HIGH);  // Turn ON relay to unlock
  locked = false;
  unlockTime = millis();
  Serial.println("Lock OPEN");
}

void lock() {
  digitalWrite(RELAY_PIN, LOW);   // Turn OFF relay to lock
  locked = true;
  Serial.println("Lock CLOSED");
}

void loadSettings() {
  // Load PIN from EEPROM
  String savedPIN = "";
  for (int i = 0; i < 4; i++) {
    char c = EEPROM.read(PIN_ADDR + i);
    if (c != 0 && c != 255) {
      savedPIN += c;
    }
  }
  
  if (savedPIN.length() == 4) {
    PIN = savedPIN;
    Serial.println("Loaded PIN from EEPROM: " + PIN);
  } else {
    // Save default PIN to EEPROM
    savePINToEEPROM(PIN);
    Serial.println("Using default PIN: " + PIN);
  }
  
  // Load admin password from EEPROM
  String savedAdminPass = "";
  for (int i = 0; i < 16; i++) {
    char c = EEPROM.read(ADMIN_PASS_ADDR + i);
    if (c == 0 || c == 255) break;
    savedAdminPass += c;
  }
  
  if (savedAdminPass.length() > 0) {
    adminPassword = savedAdminPass;
    Serial.println("Loaded admin password from EEPROM");
  }
}

void savePINToEEPROM(String newPIN) {
  for (int i = 0; i < 4; i++) {
    if (i < newPIN.length()) {
      EEPROM.write(PIN_ADDR + i, newPIN[i]);
    } else {
      EEPROM.write(PIN_ADDR + i, 0);
    }
  }
  EEPROM.commit();
}

void saveAdminPasswordToEEPROM(String newPassword) {
  for (int i = 0; i < 16; i++) {
    if (i < newPassword.length()) {
      EEPROM.write(ADMIN_PASS_ADDR + i, newPassword[i]);
    } else {
      EEPROM.write(ADMIN_PASS_ADDR + i, 0);
    }
  }
  EEPROM.commit();
}

bool validatePIN(String pin) {
  if (pin.length() != 4) return false;
  for (int i = 0; i < 4; i++) {
    if (!isdigit(pin[i])) return false;
  }
  return true;
}

void handleRoot() {
  String html = R"rawliteral(
  <!DOCTYPE html><html><head>
    <title>Smart Lock Control</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
      body { 
        font-family: Arial, sans-serif; 
        max-width: 800px; 
        margin: 0 auto; 
        padding: 20px; 
        background-color: #f5f5f5;
      }
      .container { 
        background: white; 
        padding: 30px; 
        border-radius: 10px; 
        box-shadow: 0 2px 10px rgba(0,0,0,0.1);
      }
      .status { 
        padding: 15px; 
        border-radius: 5px; 
        margin: 20px 0; 
        font-weight: bold; 
        text-align: center;
        font-size: 18px;
      }
      .locked { background-color: #ffcccc; color: #cc0000; border: 2px solid #cc0000; }
      .unlocked { background-color: #ccffcc; color: #006600; border: 2px solid #006600; }
      .lockout { background-color: #ff9900; color: white; }
      .button { 
        padding: 15px 30px; 
        font-size: 18px; 
        margin: 10px; 
        border: none; 
        border-radius: 5px; 
        cursor: pointer;
        transition: background-color 0.3s;
      }
      .open-btn { background-color: #4CAF50; color: white; }
      .open-btn:hover { background-color: #45a049; }
      .close-btn { background-color: #f44336; color: white; }
      .close-btn:hover { background-color: #da190b; }
      .virtual-keypad { 
        display: grid; 
        grid-template-columns: repeat(3, 1fr); 
        gap: 10px; 
        max-width: 300px; 
        margin: 20px auto;
      }
      .keypad-btn { 
        padding: 20px; 
        font-size: 20px; 
        background-color: #2196F3; 
        color: white; 
        border: none; 
        border-radius: 5px; 
        cursor: pointer;
      }
      .keypad-btn:hover { background-color: #0b7dda; }
      .code-display { 
        font-size: 24px; 
        letter-spacing: 5px; 
        text-align: center; 
        margin: 20px 0;
        padding: 10px;
        background-color: #f0f0f0;
        border-radius: 5px;
      }
      .tab { overflow: hidden; border: 1px solid #ccc; background-color: #f1f1f1; border-radius: 5px 5px 0 0; }
      .tab button { background-color: inherit; float: left; border: none; outline: none; cursor: pointer; padding: 14px 16px; transition: 0.3s; }
      .tab button:hover { background-color: #ddd; }
      .tab button.active { background-color: #ccc; }
      .tabcontent { display: none; padding: 20px; border: 1px solid #ccc; border-top: none; border-radius: 0 0 5px 5px; }
      .section { margin: 20px 0; padding: 15px; background-color: #f9f9f9; border-radius: 5px; }
      .success { color: green; padding: 10px; background-color: #e8f5e8; border-radius: 4px; }
      .error { color: red; padding: 10px; background-color: #ffe8e8; border-radius: 4px; }
      .info { color: blue; padding: 10px; background-color: #e8f4ff; border-radius: 4px; }
    </style>
  </head><body>
    <div class="container">
      <h1>Smart Lock Control System</h1>
      
      <div class="tab">
        <button class="tablinks active" onclick="openTab(event, 'Control')">Control</button>
        <button class="tablinks" onclick="openTab(event, 'VirtualKeypad')">Virtual Keypad</button>
        <button class="tablinks" onclick="openTab(event, 'Settings')">Settings</button>
      </div>

      <div id="Control" class="tabcontent" style="display:block;">
        <div class="section">
          <h2>Lock Status</h2>
          <div id="statusDisplay" class="status">Loading...</div>
          <div id="countdownDisplay" style="text-align: center; margin: 10px 0;"></div>
          <div id="lockoutDisplay" style="display: none;" class="status lockout">System Locked - Too many wrong attempts</div>
          <div id="wrongAttempts" style="text-align: center; margin: 10px 0;"></div>
        </div>

        <div class="section" style="text-align: center;">
          <h2>Manual Control</h2>
          <button id="openBtn" class="button open-btn" onclick="controlLock('open')">OPEN LOCK</button>
          <button id="closeBtn" class="button close-btn" onclick="controlLock('close')">CLOSE LOCK</button>
        </div>

        <div class="section">
          <h2>Keyboard Input</h2>
          <p>Enter PIN using your keyboard (4 digits):</p>
          <input type="password" id="keyboardPin" maxlength="4" style="font-size: 20px; padding: 10px; width: 100px; text-align: center;" oninput="validatePin(this)">
          <button class="button" onclick="submitKeyboardPin()" style="background-color: #2196F3;">Submit PIN</button>
          <div id="keyboardResult" style="margin-top: 10px;"></div>
        </div>
      </div>

      <div id="VirtualKeypad" class="tabcontent">
        <div class="section">
          <h2>Virtual Keypad</h2>
          <div class="code-display" id="virtualCode">____</div>
          <div class="virtual-keypad">
            <button class="keypad-btn" onclick="addVirtualDigit('1')">1</button>
            <button class="keypad-btn" onclick="addVirtualDigit('2')">2</button>
            <button class="keypad-btn" onclick="addVirtualDigit('3')">3</button>
            <button class="keypad-btn" onclick="addVirtualDigit('4')">4</button>
            <button class="keypad-btn" onclick="addVirtualDigit('5')">5</button>
            <button class="keypad-btn" onclick="addVirtualDigit('6')">6</button>
            <button class="keypad-btn" onclick="addVirtualDigit('7')">7</button>
            <button class="keypad-btn" onclick="addVirtualDigit('8')">8</button>
            <button class="keypad-btn" onclick="addVirtualDigit('9')">9</button>
            <button class="keypad-btn" onclick="addVirtualDigit('*')" style="background-color: #ff9800;">Clear</button>
            <button class="keypad-btn" onclick="addVirtualDigit('0')">0</button>
            <button class="keypad-btn" onclick="addVirtualDigit('#')" style="background-color: #4CAF50;">Enter</button>
          </div>
          <div id="virtualResult" style="margin-top: 10px;"></div>
        </div>
      </div>

      <div id="Settings" class="tabcontent">
        <div class="section">
          <h2>Change PIN</h2>
          <p>Current PIN: <span id="currentPIN">----</span></p>
          <input type="password" id="newPin" placeholder="New 4-digit PIN" maxlength="4" style="font-size: 16px; padding: 8px; margin: 5px;">
          <input type="password" id="adminPass" placeholder="Admin Password" style="font-size: 16px; padding: 8px; margin: 5px;">
          <button class="button" onclick="changePin()" style="background-color: #ff9800;">Change PIN</button>
          <div id="pinChangeResult" style="margin-top: 10px;"></div>
        </div>

        <div class="section">
          <h2>System Information</h2>
          <p><strong>WiFi:</strong> Connected to SmartLockAP</p>
          <p><strong>IP Address:</strong> 192.168.4.1</p>
          <p><strong>Auto-lock:</strong> 5 seconds after opening</p>
          <p><strong>Security:</strong> 3 wrong attempts lock system for 30 seconds</p>
          <p><strong>Wrong Attempts:</strong> <span id="wrongCount">0</span>/3</p>
        </div>
      </div>
    </div>

    <script>
      let virtualCode = "";
      let autoRelockTime = )rawliteral" + String(UNLOCK_DURATION) + R"rawliteral(;
      let unlockTimestamp = 0;

      function openTab(evt, tabName) {
        var i, tabcontent, tablinks;
        tabcontent = document.getElementsByClassName("tabcontent");
        for (i = 0; i < tabcontent.length; i++) {
          tabcontent[i].style.display = "none";
        }
        tablinks = document.getElementsByClassName("tablinks");
        for (i = 0; i < tablinks.length; i++) {
          tablinks[i].className = tablinks[i].className.replace(" active", "");
        }
        document.getElementById(tabName).style.display = "block";
        evt.currentTarget.className += " active";
      }

      function updateStatus() {
        fetch('/checkstatus')
          .then(response => response.json())
          .then(data => {
            const statusDiv = document.getElementById('statusDisplay');
            const openBtn = document.getElementById('openBtn');
            const closeBtn = document.getElementById('closeBtn');
            const countdownDiv = document.getElementById('countdownDisplay');
            const lockoutDiv = document.getElementById('lockoutDisplay');
            const wrongAttemptsDiv = document.getElementById('wrongAttempts');
            const wrongCountSpan = document.getElementById('wrongCount');
            
            if (data.locked) {
              statusDiv.innerHTML = 'STATUS: LOCKED';
              statusDiv.className = 'status locked';
              openBtn.disabled = data.lockout;
              closeBtn.disabled = true;
              countdownDiv.innerHTML = '';
            } else {
              statusDiv.innerHTML = 'STATUS: UNLOCKED';
              statusDiv.className = 'status unlocked';
              openBtn.disabled = true;
              closeBtn.disabled = false;
              const remaining = Math.max(0, Math.ceil((autoRelockTime - (Date.now() - data.unlockTime)) / 1000));
              countdownDiv.innerHTML = 'Auto-locking in: ' + remaining + ' seconds';
            }
            
            if (data.lockout) {
              lockoutDiv.style.display = 'block';
              const lockoutRemaining = Math.ceil((data.lockoutTime - Date.now()) / 1000);
              lockoutDiv.innerHTML = 'System Locked - Too many wrong attempts. Available in: ' + lockoutRemaining + 's';
            } else {
              lockoutDiv.style.display = 'none';
            }
            
            if (data.wrongAttempts > 0) {
              wrongAttemptsDiv.innerHTML = 'Wrong attempts: ' + data.wrongAttempts + '/3';
              wrongAttemptsDiv.style.color = 'orange';
            } else {
              wrongAttemptsDiv.innerHTML = '';
            }
            
            wrongCountSpan.textContent = data.wrongAttempts;
          });
      }

      function controlLock(action) {
        fetch('/' + action, { method: 'POST' })
          .then(response => {
            if (response.ok) {
              updateStatus();
            }
          });
      }

      function validatePin(input) {
        input.value = input.value.replace(/[^0-9]/g, '');
      }

      function submitKeyboardPin() {
        const pin = document.getElementById('keyboardPin').value;
        const resultDiv = document.getElementById('keyboardResult');
        
        if (pin.length !== 4) {
          resultDiv.innerHTML = '<div class="error">Please enter exactly 4 digits</div>';
          return;
        }
        
        resultDiv.innerHTML = '<div class="info">Checking PIN...</div>';
        
        fetch('/keyboardsubmit?pin=' + pin)
          .then(response => response.json())
          .then(data => {
            if (data.success) {
              resultDiv.innerHTML = '<div class="success">PIN correct! Lock opened.</div>';
              document.getElementById('keyboardPin').value = '';
              updateStatus();
            } else {
              resultDiv.innerHTML = '<div class="error">Wrong PIN! Attempts: ' + data.wrongAttempts + '/3</div>';
              if (data.lockout) {
                resultDiv.innerHTML += '<div class="error">System locked for 30 seconds</div>';
              }
              updateStatus();
            }
          })
          .catch(error => {
            resultDiv.innerHTML = '<div class="error">Error submitting PIN</div>';
          });
      }

      function addVirtualDigit(digit) {
        if (digit === '*') {
          virtualCode = "";
        } else if (digit === '#') {
          if (virtualCode.length === 4) {
            submitVirtualPin(virtualCode);
          }
        } else if (virtualCode.length < 4) {
          virtualCode += digit;
        }
        updateVirtualDisplay();
      }

      function updateVirtualDisplay() {
        let display = virtualCode;
        for (let i = virtualCode.length; i < 4; i++) {
          display += '_';
        }
        document.getElementById('virtualCode').textContent = display.split('').join(' ');
      }

      function submitVirtualPin(pin) {
        const resultDiv = document.getElementById('virtualResult');
        resultDiv.innerHTML = '<div class="info">Checking PIN...</div>';
        
        fetch('/virtualsubmit?pin=' + pin)
          .then(response => response.json())
          .then(data => {
            if (data.success) {
              resultDiv.innerHTML = '<div class="success">PIN correct! Lock opened.</div>';
              virtualCode = "";
              updateVirtualDisplay();
              updateStatus();
            } else {
              resultDiv.innerHTML = '<div class="error">Wrong PIN! Attempts: ' + data.wrongAttempts + '/3</div>';
              if (data.lockout) {
                resultDiv.innerHTML += '<div class="error">System locked for 30 seconds</div>';
              }
              virtualCode = "";
              updateVirtualDisplay();
              updateStatus();
            }
          })
          .catch(error => {
            resultDiv.innerHTML = '<div class="error">Error submitting PIN</div>';
          });
      }

      function changePin() {
        const newPin = document.getElementById('newPin').value;
        const adminPass = document.getElementById('adminPass').value;
        const resultDiv = document.getElementById('pinChangeResult');
        
        if (newPin.length !== 4 || !/^\d+$/.test(newPin)) {
          resultDiv.innerHTML = '<div class="error">PIN must be exactly 4 digits</div>';
          return;
        }
        
        if (adminPass.length < 1) {
          resultDiv.innerHTML = '<div class="error">Please enter admin password</div>';
          return;
        }
        
        resultDiv.innerHTML = '<div class="info">Changing PIN...</div>';
        
        fetch('/setpin?newpin=' + newPin + '&adminpass=' + encodeURIComponent(adminPass))
          .then(response => response.json())
          .then(data => {
            if (data.success) {
              resultDiv.innerHTML = '<div class="success">PIN changed successfully!</div>';
              document.getElementById('newPin').value = '';
              document.getElementById('adminPass').value = '';
              document.getElementById('currentPIN').textContent = newPin;
            } else {
              resultDiv.innerHTML = '<div class="error">' + data.message + '</div>';
            }
          })
          .catch(error => {
            resultDiv.innerHTML = '<div class="error">Error changing PIN</div>';
          });
      }

      function loadSettings() {
        fetch('/getsettings')
          .then(response => response.json())
          .then(data => {
            document.getElementById('currentPIN').textContent = data.pin;
          });
      }

      // Update status every second
      setInterval(updateStatus, 1000);
      updateStatus();
      loadSettings();
    </script>
  </body></html>
  )rawliteral";
  server.send(200, "text/html", html);
}

void handleOpen() {
  if (locked && !isLockedOut()) {
    unlock();
    Serial.println("Manual unlock via web.");
  }
  server.send(200, "application/json", "{\"success\":true}");
}

void handleClose() {
  if (!locked) {
    lock();
    Serial.println("Manual lock via web.");
  }
  server.send(200, "application/json", "{\"success\":true}");
}

void handleCheckStatus() {
  String json = "{";
  json += "\"locked\":" + String(locked ? "true" : "false");
  json += ",\"lockout\":" + String(isLockedOut() ? "true" : "false");
  json += ",\"wrongAttempts\":" + String(wrongPinCount);
  json += ",\"unlockTime\":" + String(unlockTime);
  
  if (isLockedOut()) {
    unsigned long remainingLockout = LOCKOUT_DURATION - (millis() - lockoutTime);
    json += ",\"lockoutTime\":" + String(millis() + remainingLockout);
  } else {
    json += ",\"lockoutTime\":0";
  }
  
  json += "}";
  server.send(200, "application/json", json);
}

void handleVirtualSubmit() {
  if (server.hasArg("pin")) {
    String pin = server.arg("pin");
    String jsonResponse = "";
    
    if (pin.length() == 4) {
      if (pin == PIN && locked && !isLockedOut()) {
        unlock();
        wrongPinCount = 0;
        jsonResponse = "{\"success\":true,\"wrongAttempts\":0}";
        Serial.println("Virtual keypad: PIN correct! Lock opened.");
      } else if (pin != PIN && locked && !isLockedOut()) {
        wrongPinCount++;
        jsonResponse = "{\"success\":false,\"wrongAttempts\":" + String(wrongPinCount) + ",\"lockout\":" + String(isLockedOut() ? "true" : "false") + "}";
        Serial.println("Virtual keypad: Wrong PIN! Attempt: " + String(wrongPinCount));
        
        if (wrongPinCount >= MAX_WRONG_ATTEMPTS) {
          lockoutTime = millis();
          Serial.println("Virtual keypad: Too many wrong attempts! Locked out.");
        }
      } else {
        jsonResponse = "{\"success\":false,\"message\":\"Already unlocked or system locked out\"}";
      }
    } else {
      jsonResponse = "{\"success\":false,\"message\":\"Invalid PIN length\"}";
    }
    
    server.send(200, "application/json", jsonResponse);
  } else {
    server.send(400, "application/json", "{\"success\":false,\"message\":\"Missing pin parameter\"}");
  }
}

void handleKeyboardSubmit() {
  if (server.hasArg("pin")) {
    String pin = server.arg("pin");
    String jsonResponse = "";
    
    if (pin.length() == 4) {
      if (pin == PIN && locked && !isLockedOut()) {
        unlock();
        wrongPinCount = 0;
        jsonResponse = "{\"success\":true,\"wrongAttempts\":0}";
        Serial.println("Keyboard input: PIN correct! Lock opened.");
      } else if (pin != PIN && locked && !isLockedOut()) {
        wrongPinCount++;
        jsonResponse = "{\"success\":false,\"wrongAttempts\":" + String(wrongPinCount) + ",\"lockout\":" + String(isLockedOut() ? "true" : "false") + "}";
        Serial.println("Keyboard input: Wrong PIN! Attempt: " + String(wrongPinCount));
        
        if (wrongPinCount >= MAX_WRONG_ATTEMPTS) {
          lockoutTime = millis();
          Serial.println("Keyboard input: Too many wrong attempts! Locked out.");
        }
      } else {
        jsonResponse = "{\"success\":false,\"message\":\"Already unlocked or system locked out\"}";
      }
    } else {
      jsonResponse = "{\"success\":false,\"message\":\"Invalid PIN length\"}";
    }
    
    server.send(200, "application/json", jsonResponse);
  } else {
    server.send(400, "application/json", "{\"success\":false,\"message\":\"Missing pin parameter\"}");
  }
}

void handleSetPin() {
  if (server.hasArg("newpin") && server.hasArg("adminpass")) {
    String newPin = server.arg("newpin");
    String adminPass = server.arg("adminpass");
    String jsonResponse = "";
    
    if (adminPass == adminPassword) {
      if (validatePIN(newPin)) {
        PIN = newPin;
        savePINToEEPROM(newPin);
        jsonResponse = "{\"success\":true,\"message\":\"PIN changed successfully\"}";
        Serial.println("PIN changed to: " + newPin);
      } else {
        jsonResponse = "{\"success\":false,\"message\":\"Invalid PIN format\"}";
      }
    } else {
      jsonResponse = "{\"success\":false,\"message\":\"Invalid admin password\"}";
    }
    
    server.send(200, "application/json", jsonResponse);
  } else {
    server.send(400, "application/json", "{\"success\":false,\"message\":\"Missing parameters\"}");
  }
}

void handleGetSettings() {
  String json = "{";
  json += "\"pin\":\"" + PIN + "\"";
  json += "}";
  server.send(200, "application/json", json);
}