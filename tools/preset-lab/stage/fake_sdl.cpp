#include <SDL2/SDL.h>
#include <windows.h>
#include <mutex>

bool stageButtons[32];
Sint16 stageAxes[4];
static Uint8 keyboard[SDL_NUM_SCANCODES];

extern "C" {
int SDL_Init(Uint32) { return 0; }
int SDL_InitSubSystem(Uint32) { return 0; }
void SDL_QuitSubSystem(Uint32) {}
Uint32 SDL_WasInit(Uint32 flags) { return flags; }
void SDL_Quit(void) {}
const char *SDL_GetError(void) { return ""; }
void SDL_Delay(Uint32 ms) { Sleep(ms); }
int SDL_PollEvent(SDL_Event *) { return 0; }
int SDL_NumJoysticks(void) { return 1; }
SDL_Joystick *SDL_JoystickOpen(int) { return (SDL_Joystick *) keyboard; }
const char *SDL_JoystickName(SDL_Joystick *) { return "Stage"; }
int SDL_JoystickNumHats(SDL_Joystick *) { return 0; }
int SDL_JoystickNumButtons(SDL_Joystick *) { return 17; }
int SDL_JoystickNumAxes(SDL_Joystick *) { return 4; }
void SDL_JoystickUpdate(void) {}
Sint16 SDL_JoystickGetAxis(SDL_Joystick *, int axis) { return axis >= 0 && axis < 4 ? stageAxes[axis] : 0; }
Uint8 SDL_JoystickGetHat(SDL_Joystick *, int) { return 0; }
Uint8 SDL_JoystickGetButton(SDL_Joystick *, int button) { return button >= 0 && button < 32 && stageButtons[button]; }
const Uint8 *SDL_GetKeyboardState(int *) { return keyboard; }
Uint32 SDL_GetMouseState(int *, int *) { return 0; }
void SDL_GL_DeleteContext(SDL_GLContext) {}
void SDL_DestroyWindow(SDL_Window *) {}
SDL_mutex *SDL_CreateMutex(void) { return (SDL_mutex *) new std::recursive_mutex; }
int SDL_LockMutex(SDL_mutex *mutex) { ((std::recursive_mutex *) mutex)->lock(); return 0; }
int SDL_UnlockMutex(SDL_mutex *mutex) { ((std::recursive_mutex *) mutex)->unlock(); return 0; }
void SDL_DestroyMutex(SDL_mutex *mutex) { delete (std::recursive_mutex *) mutex; }
}
