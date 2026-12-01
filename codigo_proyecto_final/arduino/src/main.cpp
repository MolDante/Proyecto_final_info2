#include <Arduino.h>
#include <BleGamepad.h>
#include "esp_sleep.h"
#include "driver/rtc_io.h"
#include "Joystick.h"
#include "Boton.h"


const uint8_t PIN_J1_X = 33;
const uint8_t PIN_J1_Y = 32;
const uint8_t PIN_J2_X = 35;
const uint8_t PIN_J2_Y = 34;
const uint8_t PIN_J1_SW = 25;
const uint8_t PIN_J2_SW = 26;
const uint8_t PIN_LED_ROJO = 16;
const uint8_t PIN_LED_VERDE = 18;

const unsigned long TIEMPO_CALIBRACION_MS = 1500;
const unsigned long PERIODO_MS = 20;
const bool DUPLICAR_STICK_DERECHO = true;

enum Estado { CALIBRANDO, BUSCANDO, CONECTADO };

struct Ejes {
  int throttle;
  int yaw;
  int pitch;
  int roll;
};

Estado estado = CALIBRANDO;
Ejes ejes = {0, 0, 0, 0};
unsigned long tCambioEstado = 0;
unsigned long tUltimoCiclo = 0;
String bufferSerie = "";

Joystick joyIzq(PIN_J1_X, PIN_J1_Y, false, true);
Joystick joyDer(PIN_J2_X, PIN_J2_Y, true, true);
Boton btnIzq(PIN_J1_SW);
Boton btnDer(PIN_J2_SW);
BleGamepad bleGamepad("Dron Control UTN", "UTN FRM", 100);

const char* nombreEstado(Estado e) {
  switch (e) {
    case CALIBRANDO: return "CALIBRANDO";
    case BUSCANDO:   return "BUSCANDO";
    case CONECTADO:  return "CONECTADO";
  }
  return "?";
}

void cambiarEstado(Estado nuevo) {
  estado = nuevo;
  tCambioEstado = millis();
  Serial.printf("EVT,%s\n", nombreEstado(estado));
}

void leerEjes() {
  ejes.yaw      = joyIzq.leerX();
  ejes.throttle = joyIzq.leerY();
  ejes.roll     = joyDer.leerX();
  ejes.pitch    = joyDer.leerY();
}

int ejeAGamepad(int valor) {
  return map(valor, -100, 100, -32767, 32767);
}

void enviarTelemetria() {
  Serial.printf("J,%d,%d,%d,%d,%d,%d,%d\n",
                ejes.throttle, ejes.yaw, ejes.pitch, ejes.roll,
                btnIzq.estaPresionado(), btnDer.estaPresionado(), (int)estado);
}

void enviarGamepadBle() {
  if (!bleGamepad.isConnected()) return;

  bleGamepad.setLeftThumb(ejeAGamepad(ejes.yaw), ejeAGamepad(-ejes.throttle));
  bleGamepad.setRightThumb(ejeAGamepad(ejes.roll), ejeAGamepad(-ejes.pitch));
  if (DUPLICAR_STICK_DERECHO) {
    bleGamepad.setRX(ejeAGamepad(ejes.roll));
    bleGamepad.setRY(ejeAGamepad(-ejes.pitch));
  }

  if (btnDer.estaPresionado()) bleGamepad.press(BUTTON_1); else bleGamepad.release(BUTTON_1);
  if (btnIzq.estaPresionado()) bleGamepad.press(BUTTON_2); else bleGamepad.release(BUTTON_2);

  bleGamepad.sendReport();
}

void apagar() {
  Serial.println("EVT,APAGADO");
  Serial.flush();
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);

  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  rtc_gpio_pullup_en((gpio_num_t)PIN_J1_SW);
  rtc_gpio_pulldown_dis((gpio_num_t)PIN_J1_SW);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_J1_SW, 0);
  esp_deep_sleep_start();
}

void procesarLinea(const String& linea) {
  if (linea == "CMD,OFF") {
    apagar();
  } else if (linea == "CMD,CAL") {
    cambiarEstado(CALIBRANDO);
  }
}

void leerSerie() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      procesarLinea(bufferSerie);
      bufferSerie = "";
    } else if (c != '\r') {
      bufferSerie += c;
    }
  }
}

void actualizarEstado() {
  switch (estado) {
    case CALIBRANDO:
      if (millis() - tCambioEstado >= TIEMPO_CALIBRACION_MS) {
        joyIzq.calibrar();
        joyDer.calibrar();
        cambiarEstado(BUSCANDO);
      }
      break;

    case BUSCANDO:
      if (bleGamepad.isConnected()) cambiarEstado(CONECTADO);
      break;

    case CONECTADO:
      if (!bleGamepad.isConnected()) cambiarEstado(BUSCANDO);
      break;
  }
}

void actualizarLeds() {
  bool rojo = false;
  bool verde = false;
  switch (estado) {
    case CALIBRANDO: rojo = true; verde = true; break;
    case BUSCANDO:   rojo = (millis() / 400) % 2; break;
    case CONECTADO:  verde = true; break;
  }
  digitalWrite(PIN_LED_ROJO, rojo);
  digitalWrite(PIN_LED_VERDE, verde);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  joyIzq.begin();
  joyDer.begin();
  btnIzq.begin();
  btnDer.begin();

  BleGamepadConfiguration configBle;
  configBle.setAutoReport(false);
  configBle.setAxesMin(-32767);
  configBle.setAxesMax(32767);
  bleGamepad.begin(&configBle);

  cambiarEstado(CALIBRANDO);
}

void loop() {
  btnIzq.actualizar();
  btnDer.actualizar();
  leerSerie();
  actualizarEstado();

  if (millis() - tUltimoCiclo >= PERIODO_MS) {
    tUltimoCiclo = millis();
    if (estado != CALIBRANDO) {
      leerEjes();
      enviarTelemetria();
      enviarGamepadBle();
    }
  }

  actualizarLeds();
}