#include <Keypad.h>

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

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 Keypad Test Started!");
}

void loop() {
  char key = keypad.getKey();

  if (key) {  // If a key is pressed
    Serial.print("Key Pressed: ");
    Serial.println(key);
  }
}
