#define RELAY_PIN 4  // Relay control pin

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // Start with lock OFF
  Serial.println("Solenoid lock system ready.");
}

void loop() {
  // Example: Lock opens for 5 seconds, then locks again
  Serial.println("🔓 Lock OPEN");
  digitalWrite(RELAY_PIN, HIGH);  // Turn ON relay to unlock
  delay(5000);

  Serial.println("🔒 Lock CLOSED");
  digitalWrite(RELAY_PIN, LOW);   // Turn OFF relay to lock
  delay(5000);
}
