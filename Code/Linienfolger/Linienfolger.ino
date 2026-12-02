// ---------- Pinbelegung ----------
const byte PIN_MOTOR_R_VOR   = 5;
const byte PIN_MOTOR_R_RUECK = 6;
const byte PIN_MOTOR_L_VOR   = 9;
const byte PIN_MOTOR_L_RUECK = 10;
//Gechwindigkeit nur über ein/aus

// Ultraschallsensoren
const byte PIN_US_VORNE_TRIG  = 2;   // Sensor 1: vorne
const byte PIN_US_VORNE_ECHO  = 4;
const byte PIN_US_HINTEN_TRIG = 7;   // Sensor 2: hinten
const byte PIN_US_HINTEN_ECHO = 8;
const byte PIN_US_RECHTS_TRIG = 13;  // Sensor 3: rechts
const byte PIN_US_RECHTS_ECHO = 12;

// ---------- Einstellwerte ----------
const int PWM_MIN        = 70;       // des auto losfährt und motoren genug spannung habn
const int TRIM_LINKS     = 100;      // des es grade fährt
const int TRIM_RECHTS    = 100;      // des es grade fährt (auch)
const unsigned int BREMS_MS = 60;    // bremsdauer beim bremsen
const unsigned long ECHO_TIMEOUT_US = 8000UL;  // max wartezeit auf ultraschall return
const int KEIN_ECHO = 999;           // kein echo dann 999

// ---------- Blinker ----------
const byte BLINKER_AUS = 0;
const byte BLINKER_LINKS = 1;
const byte BLINKER_RECHTS = 2;

// ---------- Zustand des Fahrzeugs ----------
enum FahrZustand { FZ_STOP, FZ_VOR, FZ_RUECK, FZ_DREH_L, FZ_DREH_R,
                   FZ_KURVE_L, FZ_KURVE_R, FZ_RKURVE_L, FZ_RKURVE_R };
FahrZustand fahrZustand = FZ_STOP;   // was das Auto gerade tut (andere systeme lesen das mit)
int  geschwindigkeit = 60;           // Geschwindigkeit (0-100)
int  kurvenFaktor = 30;              // Claude sagt das braucht man: Innenseite in % der Außenseite (0 = Innenseite steht)
int  trimKorrektur = 0;              // Claude sagt das braucht man: Feintrimmung in Zehntelprozent: > 0 = linke Seite langsamer, < 0 = rechte Seite langsamer (kann ein Programm selbst lernen)
bool vorwaertsGesperrt = false;      // fahren blockiert
byte blinkerWunsch = BLINKER_AUS;    // blinker manuell setzten

void assistenzTick();                // Haken für Zusatzsysteme, wird weiter unten definiert

// ---------- Motoransteuerung ----------
// -100 (voll rückwärts) ... 0 (stehen) ... +100 (voll vorwärts)
// trimPromille: 1000 = unverändert, 950 = 5 % schwächer
void setzeMotor(byte pinVor, byte pinRueck, int prozent, int trimPromille) {
  prozent = constrain(prozent, -100, 100);
  int pwm = 0;
  if (prozent != 0) pwm = map(abs(prozent), 1, 100, PWM_MIN, 255);
  pwm = constrain((int)((long)pwm * trimPromille / 1000), 0, 255);
  if (prozent >= 0) {
    analogWrite(pinRueck, 0);
    analogWrite(pinVor, pwm);
  } else {
    analogWrite(pinVor, 0);
    analogWrite(pinRueck, pwm);
  }
}

// Zentrale Stelle für ALLE Fahrbefehle: links/rechts in % (-100..100)
void fahre(int links, int rechts) {
  if (vorwaertsGesperrt && (links + rechts) > 0) {
    links = 0;
    rechts = 0;
    fahrZustand = FZ_STOP;
  }
  int trimL = TRIM_LINKS * 10  - (trimKorrektur > 0 ? trimKorrektur : 0);
  int trimR = TRIM_RECHTS * 10 + (trimKorrektur < 0 ? trimKorrektur : 0);
  setzeMotor(PIN_MOTOR_L_VOR, PIN_MOTOR_L_RUECK, links, trimL);
  setzeMotor(PIN_MOTOR_R_VOR, PIN_MOTOR_R_RUECK, rechts, trimR);
}

void initFahrbasis() {
  pinMode(PIN_MOTOR_L_VOR, OUTPUT);
  pinMode(PIN_MOTOR_L_RUECK, OUTPUT);
  pinMode(PIN_MOTOR_R_VOR, OUTPUT);
  pinMode(PIN_MOTOR_R_RUECK, OUTPUT);
  pinMode(PIN_US_VORNE_TRIG, OUTPUT);
  pinMode(PIN_US_VORNE_ECHO, INPUT);
  pinMode(PIN_US_HINTEN_TRIG, OUTPUT);
  pinMode(PIN_US_HINTEN_ECHO, INPUT);
  pinMode(PIN_US_RECHTS_TRIG, OUTPUT);
  pinMode(PIN_US_RECHTS_ECHO, INPUT);
  pinMode(PIN_IR_LINKS, INPUT);
  pinMode(PIN_IR_RECHTS, INPUT);
  fahre(0, 0);
}

// ---------- Fahrfunktionen (laut Projektauftrag) ----------
void setzeGeschwindigkeit(int prozent) {   // Regulierung der Fahrgeschwindigkeit
  geschwindigkeit = constrain(prozent, 0, 100);
}

int innenGeschwindigkeit() {               // langsamere Seite bei Kurven
  return geschwindigkeit * kurvenFaktor / 100;
}

void vorwaerts() {
  fahrZustand = FZ_VOR;
  fahre(geschwindigkeit, geschwindigkeit);
}

void rueckwaerts() {
  fahrZustand = FZ_RUECK;
  fahre(-geschwindigkeit, -geschwindigkeit);
}

void drehenLinks() {                       // auf der Stelle drehen
  fahrZustand = FZ_DREH_L;
  fahre(-geschwindigkeit, geschwindigkeit);
}

void drehenRechts() {
  fahrZustand = FZ_DREH_R;
  fahre(geschwindigkeit, -geschwindigkeit);
}

void kurveLinks() {                        // vorwärts, linke Seite langsamer
  fahrZustand = FZ_KURVE_L;
  fahre(innenGeschwindigkeit(), geschwindigkeit);
}

void kurveRechts() {                       // vorwärts, rechte Seite langsamer
  fahrZustand = FZ_KURVE_R;
  fahre(geschwindigkeit, innenGeschwindigkeit());
}

// Rückwärtskurven: Das HECK schwenkt in die genannte Richtung.
void rueckwaertsKurveLinks() {             // Heck nach links: linke Seite langsamer
  fahrZustand = FZ_RKURVE_L;
  fahre(-innenGeschwindigkeit(), -geschwindigkeit);
}

void rueckwaertsKurveRechts() {            // Heck nach rechts: rechte Seite langsamer
  fahrZustand = FZ_RKURVE_R;
  fahre(-geschwindigkeit, -innenGeschwindigkeit());
}

void anhalten() {                          // kurz aktiv bremsen, dann Motoren frei geben
  fahrZustand = FZ_STOP;
  digitalWrite(PIN_MOTOR_L_VOR, HIGH);     // alle IN-Eingänge HIGH = L298N bremst (Schnellstopp)
  digitalWrite(PIN_MOTOR_L_RUECK, HIGH);
  digitalWrite(PIN_MOTOR_R_VOR, HIGH);
  digitalWrite(PIN_MOTOR_R_RUECK, HIGH);
  delay(BREMS_MS);
  fahre(0, 0);
}

// ---------- Ultraschall ----------
// Liefert den Abstand in cm; KEIN_ECHO, wenn nichts innerhalb von ca. 137 cm erkannt wird.
int messeAbstandCm(byte trigPin, byte echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(3);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  unsigned long dauer = pulseIn(echoPin, HIGH, ECHO_TIMEOUT_US);
  if (dauer == 0) return KEIN_ECHO;
  return (int)(dauer / 58UL);
}

// ---------- Warten ohne zu blockieren ----------
void warteMs(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    assistenzTick();
  }
}

// =====================================================================
//  PROGRAMM: LINIENFOLGER
// =====================================================================

// ---------- Pinbelegung der Linien-Sensoren ----------
const byte PIN_IR_LINKS  = A0; //LDR links
const byte PIN_IR_RECHTS = A1; //LDR rechts

// ---------- Einstellwerte ----------
const byte SCHWARZ = HIGH;                      // falls LDRs 0 und 1 vertauschen
const int  FAHR_GESCHW = 80;                    // Geschwindigkeit auf der Linie in %
const int  SUCH_GESCHW = 50;                    // Geschwindigkeit beim Suchen in %
const unsigned long LUECKE_UEBERBRUECKEN_MS = 50;  // Linie weg und trotzdem geradeaus
const unsigned long SCHARFE_KURVE_MS = 200;     // einseitig so lange -> auf der Stelle drehen
const unsigned long SUCH_TIMEOUT_MS = 4000;     // Linie weg -> STOP
const unsigned long START_VERZOEGERUNG_MS = 7500;   // nach reset 7.5s GO

// ---------- Merker ----------
const byte SEITE_KEINE  = 0;
const byte SEITE_LINKS  = 1;
const byte SEITE_RECHTS = 2;

byte zuletztGesehen = SEITE_LINKS;       // zuletzt gesehen linie seite
byte einseitigSeite = SEITE_KEINE;    // wo keine linie
unsigned long einseitigSeitMs = 0;    // seit wann eine seite linie weg
bool linieWeg = false;
unsigned long linieWegSeitMs = 0;     // seit wann linie weg
bool gestoppt = false;                // Auto steht, weil Linie weg

// ---------- Sensoren ----------
bool linkerSensorSchwarz()  { return digitalRead(PIN_IR_LINKS)  == SCHWARZ; }
bool rechterSensorSchwarz() { return digitalRead(PIN_IR_RECHTS) == SCHWARZ; }

// ---------- Fahrentscheidungen ----------
// Linie mittig unter beiden Sensoren: geradeaus
void linieGerade() {
  einseitigSeite = SEITE_KEINE;
  linieWeg = false;
  gestoppt = false;
  setzeGeschwindigkeit(FAHR_GESCHW);
  vorwaerts();
}

// Nur ein Sensor sieht die Linie: zu dieser Seite zurücklenken
void linieKorrigieren(byte seite) {
  unsigned long jetzt = millis();
  linieWeg = false;
  gestoppt = false;
  zuletztGesehen = seite;
  if (einseitigSeite != seite) {        // neue Abweichung
    einseitigSeite = seite;
    einseitigSeitMs = jetzt;
  }
  bool scharf = (jetzt - einseitigSeitMs) >= SCHARFE_KURVE_MS;   // lange Abweichung = enge Kurve
  setzeGeschwindigkeit(FAHR_GESCHW);
  if (seite == SEITE_LINKS) {
    if (scharf) drehenLinks(); else kurveLinks();
  } else {
    if (scharf) drehenRechts(); else kurveRechts();
  }
}

// Beide Sensoren sehen weiß: Lücke überbrücken, dann suchen, dann stoppen
void linieVerloren() {
  unsigned long jetzt = millis();
  einseitigSeite = SEITE_KEINE;
  if (!linieWeg) {
    linieWeg = true;
    linieWegSeitMs = jetzt;
  }
  unsigned long dauer = jetzt - linieWegSeitMs;
  if (dauer < LUECKE_UEBERBRUECKEN_MS) {
    return;
  }
  if (dauer < SUCH_TIMEOUT_MS) {
    setzeGeschwindigkeit(SUCH_GESCHW);
    if (zuletztGesehen == SEITE_LINKS) drehenLinks(); else drehenRechts();
  } else if (!gestoppt) {
    anhalten();
    gestoppt = true;
  }
}

void linieFolgen() {
  bool links  = linkerSensorSchwarz();
  bool rechts = rechterSensorSchwarz();

  if (links && rechts)      linieGerade();
  else if (links)           linieKorrigieren(SEITE_LINKS);
  else if (rechts)          linieKorrigieren(SEITE_RECHTS);
  else                      linieVerloren();
}

// ---------- Zeug für Zusatzsysteme - wenn noch zeit ist----------
void assistenzTick() {
}

// =====================================================================
void setup() {
  initFahrbasis();
  kurvenFaktor = 30;                    // Kurvenschärfe: kleiner = engere Kurven
  setzeGeschwindigkeit(FAHR_GESCHW);
  warteMs(START_VERZOEGERUNG_MS);       // Zeit zum auto auf linie stellen
}

void loop() {
  assistenzTick();
  linieFolgen();
}
