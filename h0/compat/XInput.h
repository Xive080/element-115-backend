// shim minimo de XInput (solo tipos; sin pad real)
#pragma once
#include <stdint.h>
struct _XINPUT_GAMEPAD { uint16_t wButtons; uint8_t bLeftTrigger, bRightTrigger; int16_t sThumbLX, sThumbLY, sThumbRX, sThumbRY; };
struct _XINPUT_STATE { uint32_t dwPacketNumber; _XINPUT_GAMEPAD Gamepad; };
struct _XINPUT_VIBRATION { uint16_t wLeftMotorSpeed, wRightMotorSpeed; };
struct _XINPUT_CAPABILITIES { uint8_t Type, SubType; uint16_t Flags; _XINPUT_GAMEPAD Gamepad; _XINPUT_VIBRATION Vibration; };
typedef _XINPUT_GAMEPAD XINPUT_GAMEPAD; typedef _XINPUT_STATE XINPUT_STATE; typedef _XINPUT_VIBRATION XINPUT_VIBRATION; typedef _XINPUT_CAPABILITIES XINPUT_CAPABILITIES;
