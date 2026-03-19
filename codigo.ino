#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <TimerOne.h> 

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define SCREEN_ADDRESS 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const int potPin = A0;
const int buttonPin = 2; 
const int signalPin = 9; 

struct Rango {
  int min;
  int max;
  char nombre[12];
};

const int numRangos = 3;
Rango listaRangos[numRangos] = {
  {10, 400, "10-400Hz"},
  {400, 1000, "400-1kHz"},
  {1000, 2000, "1k-2kHz"}
};

enum Estado { OPERACION, SET_RANGO, SET_DUTY, SET_CONTROL };
Estado modoActual = OPERACION;
enum TipoControl { CTRL_FREQ, CTRL_DUTY };
TipoControl controlPrincipal = CTRL_FREQ;

int rangoActual = 0, rangoEdicion = 0;
int dutyCycle = 50, dutyEdicion = 50;
bool running = false;
long frequency = 100;

const int POT_MIN = 15;
const int POT_MAX = 975;
long totalLecturas = 0;
const int numLecturas = 15;
int lecturas[numLecturas];
int indiceLectura = 0;

unsigned long timeButtonDown;
bool buttonLastState = HIGH;
bool isLongPress = false;

void setup() {
  // --- FIX PARA PANTALLA CONGELADA AL ARRANQUE ---
  delay(1000); // Espera 1 segundo a que el voltaje se estabilice
  Wire.begin(); // Inicia el bus I2C manualmente
  // -----------------------------------------------

  pinMode(buttonPin, INPUT_PULLUP);
  pinMode(signalPin, OUTPUT);
  Timer1.initialize(10000); 
  Timer1.disablePwm(signalPin); 

  // Intentar inicializar la pantalla
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    // Si falla, intentamos una vez más después de otra pequeña espera
    delay(500);
    display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);
  }

  for (int i = 0; i < numLecturas; i++) lecturas[i] = 0;
  
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(25, 12);
  display.print("TESTER V6.1");
  display.display();
  delay(1000);
}

void loop() {
  // --- LÓGICA DE BOTÓN ---
  bool buttonState = digitalRead(buttonPin);
  if (buttonState == LOW && buttonLastState == HIGH) { timeButtonDown = millis(); isLongPress = false; }
  
  if (buttonState == HIGH && buttonLastState == LOW) {
    if (!isLongPress && (millis() - timeButtonDown > 50)) {
      if (modoActual == OPERACION) running = !running;
      else if (modoActual == SET_RANGO) modoActual = SET_DUTY;
      else if (modoActual == SET_DUTY) modoActual = SET_CONTROL;
      else if (modoActual == SET_CONTROL) modoActual = SET_RANGO;
    }
  }

  if (buttonState == LOW && !isLongPress) {
    if (millis() - timeButtonDown > 1500) {
      isLongPress = true;
      if (modoActual == OPERACION) {
        modoActual = SET_RANGO;
        running = false;
        Timer1.disablePwm(signalPin);
      } else {
        rangoActual = rangoEdicion;
        dutyCycle = dutyEdicion;
        modoActual = OPERACION;
      }
    }
  }
  buttonLastState = buttonState;

  // --- LECTURA POT ---
  totalLecturas -= lecturas[indiceLectura];
  lecturas[indiceLectura] = analogRead(potPin);
  totalLecturas += lecturas[indiceLectura];
  indiceLectura = (indiceLectura + 1) % numLecturas;
  int promedio = constrain(totalLecturas / numLecturas, POT_MIN, POT_MAX);

  // --- LÓGICA DE MODOS ---
  if (modoActual == SET_RANGO) {
    rangoEdicion = map(promedio, POT_MIN, POT_MAX, 0, numRangos - 1);
  } 
  else if (modoActual == SET_DUTY) {
    dutyEdicion = map(promedio, POT_MIN, POT_MAX, 1, 99);
  } 
  else if (modoActual == SET_CONTROL) {
    controlPrincipal = (promedio > 512) ? CTRL_DUTY : CTRL_FREQ;
  }
  else {
    if (controlPrincipal == CTRL_FREQ) {
      long fTemp = map(promedio, POT_MIN, POT_MAX, listaRangos[rangoActual].min, listaRangos[rangoActual].max);
      if(abs(fTemp - frequency) > 1) frequency = fTemp;
    } else {
      dutyCycle = map(promedio, POT_MIN, POT_MAX, 1, 99);
    }
    
    if (running) {
      Timer1.setPeriod(1000000 / frequency);
      Timer1.pwm(signalPin, map(dutyCycle, 0, 100, 0, 1023));
    } else {
      Timer1.disablePwm(signalPin);
      digitalWrite(signalPin, LOW);
    }
  }

  dibujarPantalla();
}

void dibujarPantalla() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  if (modoActual == SET_DUTY) {
    display.drawRect(10, 0, 108, 5, SSD1306_WHITE);
    display.fillRect(11, 1, map(dutyEdicion, 1, 99, 0, 106), 3, SSD1306_WHITE);
  } else {
    int sel = (modoActual == SET_RANGO) ? rangoEdicion : rangoActual;
    for (int i = 0; i < numRangos; i++) {
      display.drawRect(10 + (i * 38), 0, 34, 5, SSD1306_WHITE);
      if (i == sel) display.fillRect(11 + (i * 38), 1, 32, 3, SSD1306_WHITE);
    }
  }

  if (modoActual == SET_RANGO) {
    display.setTextSize(1); display.setCursor(0, 8); display.print("RANGO:");
    display.setTextSize(2); display.setCursor(0, 17); display.print(listaRangos[rangoEdicion].nombre);
  } 
  else if (modoActual == SET_DUTY) {
    display.setTextSize(1); display.setCursor(0, 8); display.print("DUTY:");
    display.setTextSize(2); display.setCursor(0, 17); display.print(dutyEdicion); display.print("%");
  } 
  else if (modoActual == SET_CONTROL) {
    display.setTextSize(1); display.setCursor(0, 8); display.print("CONTROL POTE:");
    display.setTextSize(2); display.setCursor(0, 17);
    display.print(controlPrincipal == CTRL_FREQ ? "FRECUENCIA" : "DUTY %");
  }
  else {
    display.setTextSize(2); display.setCursor(0, 10);
    display.print(frequency); display.setTextSize(1); display.print("hz");
    display.setCursor(65, 10); 
    display.print(controlPrincipal == CTRL_FREQ ? ">FRQ " : ">DTY ");
    display.print("D:"); display.print(dutyCycle); display.print("%");

    display.drawRoundRect(102, 19, 24, 10, 5, SSD1306_WHITE);
    if (running) {
      display.fillRoundRect(102, 19, 24, 10, 5, SSD1306_WHITE);
      display.fillCircle(120, 24, 3, SSD1306_BLACK);
    } else {
      display.fillCircle(108, 24, 3, SSD1306_WHITE);
    }

    int bx = 10, by = 31, bw = 108;
    display.drawFastHLine(bx, by, bw, SSD1306_WHITE);
    for(int i=0; i<=4; i++) display.drawFastVLine(bx + (i * (bw/4)), by-2, 3, SSD1306_WHITE);
    int pos = (controlPrincipal == CTRL_FREQ) ? 
              map(frequency, listaRangos[rangoActual].min, listaRangos[rangoActual].max, 0, bw) :
              map(dutyCycle, 1, 99, 0, bw);
    display.fillRect(bx + pos - 2, by - 4, 5, 4, SSD1306_WHITE);
  }
  display.display();
}
