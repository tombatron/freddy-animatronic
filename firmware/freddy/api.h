// The API: JSON commands in, JSON state out. The web pages use it, and so will the PC.
// Every way of moving Freddy goes through apiCommand(), so the safety rules live in one place.
//
// Commands (each may carry "id"; the reply echoes it as {"evt":"ack"} or {"evt":"error"}):
//   {"cmd":"stop"}
//   {"cmd":"home"}                                       everything home
//   {"cmd":"shoulder","side":"L|R|both","to":"up|down|home|stop|0..1"}   up = the arm's raise time
//   {"cmd":"elbow","side":"L|R","pos":min..max,"ms":200..5000}   (right -700..350, left -690..550)
//   {"cmd":"eyes","to":-100..100}  {"cmd":"eyes","sweep":true|false}
//   {"cmd":"leds","effect":"off|steady|breathe|flicker|stock_flicker","level":0..100}
//   {"cmd":"show","name":"demo","from":0}                play a show: homes first (or gets into the position at
//                                                        "from" seconds), then plays. STOP or any manual move ends it
//   {"cmd":"sound","clip":"laugh"}  {"cmd":"sound","stop":true}  {"cmd":"volume","level":0..100}
//   {"cmd":"stream","rate":16000,"buffer_ms":300} then binary frames of 16-bit mono PCM, then {"cmd":"stream_end"}
//   {"cmd":"clear_faults"}
//   {"cmd":"unlock","pin":"...."}                        unlocks the settings commands for this connection
//   {"cmd":"settings"}  {"cmd":"set","key":"...","value":n}  {"cmd":"settings_reset"}
//   {"cmd":"pin","new":"...."}  {"cmd":"eyes_calibrate"}  {"cmd":"eyes_swap"}
//   {"cmd":"arm_calibrate","side":"L|R"}                raise for the raise time, then time the lower to the bottom
// Events out: {"evt":"state",...} pushed on change, {"evt":"log","lines":[...]}, {"evt":"settings",...}
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Runs one command. unlocked: this connection entered the PIN (the call may set it).
String apiCommand(const char *json, bool &unlocked);
// A show step (an API command object). Returns "" when it ran, else the error.
String apiShowCommand(JsonObjectConst c);
String apiState();
String apiSettings();
