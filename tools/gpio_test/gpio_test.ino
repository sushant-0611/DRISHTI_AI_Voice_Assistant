// Temporary hardware test: prints raw button-pin levels over serial.
const int P19 = 19, P5 = 5, P0 = 0;
int s19 = -1, s5 = -1, s0 = -1;
unsigned long hb = 0;

void setup() {
  Serial.begin(115200);
  pinMode(P19, INPUT_PULLUP);
  pinMode(P5, INPUT_PULLUP);
  pinMode(P0, INPUT_PULLUP);
  delay(300);
  Serial.println();
  Serial.println("GPIO TEST READY");
}

void loop() {
  int a = digitalRead(P19), b = digitalRead(P5), c = digitalRead(P0);
  if (a != s19 || b != s5 || c != s0) {
    Serial.printf("CHANGE t=%lu G19=%d G5=%d G0=%d\n", millis(), a, b, c);
    s19 = a; s5 = b; s0 = c;
  }
  if (millis() - hb > 5000) {
    hb = millis();
    Serial.printf("HB t=%lu G19=%d G5=%d G0=%d\n", millis(), a, b, c);
  }
  delay(20);
}
