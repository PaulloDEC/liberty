/* Minimal SDL2 declarations for compile-testing in an environment without SDL2 headers.
 * Layouts match SDL 2.0.x; real builds use the real <SDL.h>. */
#ifndef SDL_SHIM_H
#define SDL_SHIM_H
#include <stdint.h>
typedef uint8_t Uint8; typedef int16_t Sint16; typedef uint16_t Uint16; typedef int32_t Sint32; typedef uint32_t Uint32; typedef uint64_t Uint64;
typedef struct SDL_Window SDL_Window; typedef struct SDL_Renderer SDL_Renderer; typedef struct SDL_Texture SDL_Texture;
typedef struct _SDL_GameController SDL_GameController;
typedef Sint32 SDL_Keycode; typedef int SDL_Scancode; typedef Sint32 SDL_JoystickID; typedef Uint32 SDL_AudioDeviceID;
typedef struct { SDL_Scancode scancode; SDL_Keycode sym; Uint16 mod; Uint32 unused; } SDL_Keysym;
typedef struct { Uint32 type, timestamp, windowID; Uint8 state, repeat, padding2, padding3; SDL_Keysym keysym; } SDL_KeyboardEvent;
typedef struct { Uint32 type, timestamp; SDL_JoystickID which; Uint8 axis, padding1, padding2, padding3; Sint16 value; Uint16 padding4; } SDL_ControllerAxisEvent;
typedef struct { Uint32 type, timestamp; SDL_JoystickID which; Uint8 button, state, padding1, padding2; } SDL_ControllerButtonEvent;
typedef struct { Uint32 type, timestamp; Sint32 which; } SDL_ControllerDeviceEvent;
typedef union { Uint32 type; SDL_KeyboardEvent key; SDL_ControllerAxisEvent caxis; SDL_ControllerButtonEvent cbutton; SDL_ControllerDeviceEvent cdevice; Uint8 padding[56]; } SDL_Event;
typedef void (*SDL_AudioCallback)(void *userdata, Uint8 *stream, int len);
typedef struct { int freq; Uint16 format; Uint8 channels, silence; Uint16 samples, padding; Uint32 size; SDL_AudioCallback callback; void *userdata; } SDL_AudioSpec;
typedef struct { int x, y, w, h; } SDL_Rect;
#define SDL_INIT_TIMER 0x1u
#define SDL_INIT_AUDIO 0x10u
#define SDL_INIT_VIDEO 0x20u
#define SDL_INIT_GAMECONTROLLER 0x2000u
#define SDL_QUIT 0x100
#define SDL_KEYDOWN 0x300
#define SDL_KEYUP 0x301
#define SDL_CONTROLLERAXISMOTION 0x650
#define SDL_CONTROLLERBUTTONDOWN 0x651
#define SDL_CONTROLLERBUTTONUP 0x652
#define SDL_CONTROLLERDEVICEADDED 0x653
#define SDL_CONTROLLERDEVICEREMOVED 0x654
#define SDL_WINDOW_FULLSCREEN_DESKTOP 0x1001u
#define SDL_WINDOW_RESIZABLE 0x20u
#define SDL_WINDOW_ALLOW_HIGHDPI 0x2000u
#define SDL_WINDOWPOS_CENTERED 0x2FFF0000
#define SDL_RENDERER_ACCELERATED 0x2u
#define SDL_RENDERER_PRESENTVSYNC 0x4u
#define SDL_PIXELFORMAT_ARGB8888 0x16362004u
#define SDL_TEXTUREACCESS_STREAMING 1
#define AUDIO_S16SYS 0x8010
#define SDL_HINT_RENDER_SCALE_QUALITY "SDL_RENDER_SCALE_QUALITY"
#define KMOD_ALT 0x0300
int SDL_Init(Uint32); void SDL_Quit(void); const char *SDL_GetError(void);
SDL_Window *SDL_CreateWindow(const char *, int, int, int, int, Uint32); void SDL_DestroyWindow(SDL_Window *);
int SDL_SetWindowFullscreen(SDL_Window *, Uint32); Uint32 SDL_GetWindowFlags(SDL_Window *);
SDL_Renderer *SDL_CreateRenderer(SDL_Window *, int, Uint32);
int SDL_RenderSetLogicalSize(SDL_Renderer *, int, int); int SDL_RenderSetIntegerScale(SDL_Renderer *, int);
SDL_Texture *SDL_CreateTexture(SDL_Renderer *, Uint32, int, int, int);
int SDL_UpdateTexture(SDL_Texture *, const SDL_Rect *, const void *, int);
int SDL_RenderClear(SDL_Renderer *); int SDL_RenderCopy(SDL_Renderer *, SDL_Texture *, const SDL_Rect *, const SDL_Rect *);
void SDL_RenderPresent(SDL_Renderer *); int SDL_SetRenderDrawColor(SDL_Renderer *, Uint8, Uint8, Uint8, Uint8);
int SDL_PollEvent(SDL_Event *); Uint32 SDL_GetTicks(void); Uint64 SDL_GetPerformanceCounter(void); Uint64 SDL_GetPerformanceFrequency(void);
void SDL_Delay(Uint32); int SDL_ShowSimpleMessageBox(Uint32, const char *, const char *, SDL_Window *);
int SDL_SetHint(const char *, const char *); int SDL_ShowCursor(int);
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *, int, const SDL_AudioSpec *, SDL_AudioSpec *, int);
void SDL_PauseAudioDevice(SDL_AudioDeviceID, int); void SDL_LockAudioDevice(SDL_AudioDeviceID); void SDL_UnlockAudioDevice(SDL_AudioDeviceID);
int SDL_NumJoysticks(void); int SDL_IsGameController(int); SDL_GameController *SDL_GameControllerOpen(int); void SDL_GameControllerClose(SDL_GameController *);
#endif
