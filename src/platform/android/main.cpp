#include "src/platform/android/storyland_android_gl.h"
#include "src/storyland/storyland_editor_visibility.h"
#include <GLES3/gl3.h>
#include <SDL.h>
#include <jni.h>
#undef glUseProgram
#undef glEnable
#undef glDisable
#undef glDrawArrays
#undef glDrawElements
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"
#include "src/platform/android/storyland_android_movie.h"
#include "src/storyland/storyland_opening_movies.h"
#include "src/storyland/storyland_credits_visuals.h"
#include "src/storyland/storyland_game_files.h"
#include "src/storyland/storyland_display_settings.h"
#include "src/storyland/storyland_no_water.h"
#include "src/storyland/storyland_lava_fire.h"
#include "src/storyland/storyland_user_directories.h"
#include "src/platform/android/storyland_android_resources.h"
#include "src/storyland/storyland_lcs_extended_features.h"
#include "src/platform/android/storyland_android_layout.h"
#include "src/platform/android/storyland_android_workspace.h"
#include "src/platform/android/storyland_android_live_viewport.h"
#include "src/platform/android/storyland_android_dive_controls.h"
#include "src/platform/android/storyland_android_presentation.h"
#include <fstream>
#include "src/platform/linux/storyland_linux_audio.h"
#include "src/storyland/storyland_vehicle_siren.h"
#include "src/platform/linux/storyland_linux_renderer.h"
#include "src/platform/linux/storyland_loading_presentation.h"
#include "src/graphics/storyland_game_menu.h"
#include "src/platform/linux/storyland_portable_psp_frontend.h"
#include "src/re/reVCS/frontend/LoadingChapter.h"
#include "src/graphics/storyland_mesh_effects_ui.h"
#include "src/graphics/storyland_frontend_widgets.h"
#include "src/graphics/storyland_play_options_ui.h"
#include "src/graphics/storyland_psychic_options_ui.h"
#include "src/graphics/storyland_cheat_ui.h"
#include "src/graphics/storyland_test_object_editor_ui.h"
#include "src/graphics/storyland_scene_bookmarks_ui.h"
#include "src/graphics/storyland_debug_log_ui.h"
#include "src/storyland/storyland_scm_debugger_ui.h"
#include "src/ps2/storyland_ps2_experimental_ui.h"
#define STORYLAND_PSP_DISPLAY_OPENGL 1
#include "src/psp/storyland_psp_experimental_ui.h"
#include "src/graphics/storyland_graphics_quality_ui.h"
#include "src/platform/linux/storyland_linux_session.h"
#include "src/platform/linux/storyland_world_outliner.h"
#include "src/platform/linux/storyland_live_runtime_inspector.h"
#include "src/storyland/storyland_play_test_weapons.h"
#include "src/storyland/storyland_pc_input.h"
#include "src/storyland/storyland_bike_controls.h"
#include "src/platform/linux/storyland_portable_coop_panel.h"
#include "src/platform/linux/storyland_portable_chat.h"
#include "src/storyland/storyland_unicode_font.h"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <future>
#include <map>
#include <mutex>
#include <thread>

namespace {
std::mutex requestMutex;
std::string requestedGame, importedResource, importedResourceName, requestedArchive, requestedCompanion;
int importedToken = 0;
struct PhoneMetrics { float density = 1; ImVec4 safe{0,0,0,0}; };
PhoneMetrics phoneMetrics() {
    PhoneMetrics result;
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return result;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type,"getLayoutMetrics","()[F");
    auto values = method ? static_cast<jfloatArray>(env->CallObjectMethod(activity,method)) : nullptr;
    if (values && env->GetArrayLength(values) == 5) {
        float numbers[5]; env->GetFloatArrayRegion(values,0,5,numbers);
        result.density = numbers[0]; result.safe = {numbers[1],numbers[2],numbers[3],numbers[4]};
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (values) env->DeleteLocalRef(values);
    env->DeleteLocalRef(type); env->DeleteLocalRef(activity);
    return result;
}
void setProgramMusic(int track) {
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type,"setProgramMusic","(I)V");
    if (method) env->CallVoidMethod(activity,method,track);
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
}
std::string programMusicError() {
    std::string result;
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return result;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type,"getProgramMusicError","()Ljava/lang/String;");
    auto value = method ? static_cast<jstring>(env->CallObjectMethod(activity,method)) : nullptr;
    if (value) {
        const char* text = env->GetStringUTFChars(value,nullptr);
        if (text) { result=text;env->ReleaseStringUTFChars(value,text); }
        env->DeleteLocalRef(value);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    return result;
}
float programMusicPulse() {
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return 0;
    float result = 0;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type,"getProgramMusicPulse","()F");
    if (method) result = env->CallFloatMethod(activity,method);
    if (env->ExceptionCheck()) { env->ExceptionClear(); result = 0; }
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(activity);
    return std::isfinite(result) ? std::clamp(result,0.f,1.f) : 0.f;
}
void chooseResource(int token) {
    auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!env || !activity) return;
    jclass type = env->GetObjectClass(activity);
    jmethodID method = env->GetMethodID(type,"chooseResourceFile","(I)V");
    if (method) env->CallVoidMethod(activity,method,token);
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(type); env->DeleteLocalRef(activity);
}
void chooseGame() {
  auto *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
  jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
  if (!env || !activity)
    return;
  jclass type = env->GetObjectClass(activity);
  jmethodID method = env->GetMethodID(type, "chooseGame", "()V");
  if (method)
    env->CallVoidMethod(activity, method);
  if (env->ExceptionCheck())
    env->ExceptionClear();
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
}
std::vector<std::filesystem::path>
movieFiles(const std::filesystem::path &root) {
  std::vector<std::filesystem::path> result;
  std::error_code error;
  std::filesystem::recursive_directory_iterator iterator(
      root, std::filesystem::directory_options::skip_permission_denied, error),
      end;
  for (; iterator != end && !error; iterator.increment(error)) {
    if (iterator.depth() >= 3)
      iterator.disable_recursion_pending();
    if (!iterator->is_regular_file(error))
      continue;
    auto extension = iterator->path().extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    if (extension == ".pss" || extension == ".pmf")
      result.push_back(iterator->path());
    if (result.size() >= 256)
      break;
  }
  std::sort(result.begin(), result.end());
  return result;
}
std::filesystem::path bundledOpeningMovie(const std::string& filename) {
  const auto installed = storylandFindBundledOpeningMovie({}, filename);
  if (!installed.empty()) return installed;
  const auto asset = std::filesystem::path("movies") / filename;
  auto* input = SDL_RWFromFile(asset.u8string().c_str(), "rb");
  if (!input) return {};
  const auto size = SDL_RWsize(input);
  SDL_RWclose(input);
  return size > 0 ? asset : std::filesystem::path{};
}
void exportFiles(const std::filesystem::path &path) {
  auto *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
  jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
  if (!env || !activity)
    return;
  jclass type = env->GetObjectClass(activity);
  jmethodID method =
      env->GetMethodID(type, "exportFiles", "(Ljava/lang/String;)V");
  jstring value = env->NewStringUTF(path.u8string().c_str());
  if (method && value)
    env->CallVoidMethod(activity, method, value);
  if (env->ExceptionCheck())
    env->ExceptionClear();
  if (value)
    env->DeleteLocalRef(value);
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
}
struct LoadResult {
  std::unique_ptr<StorylandLinuxSession> session;
  std::string error;
};
struct Finger {
  float x = 0, y = 0, startX = 0, startY = 0;
  int action = -1;
  float sampledX = 0, sampledY = 0;
};
struct Button {
  const char *label;
  float x, y;
};
const Button buttons[] = {{"Aim", .73f, .58f},  {"Fire", .88f, .58f},
                          {"Jump", .73f, .75f}, {"Enter", .88f, .75f},
                          {"Run", .58f, .88f},  {"Reload", .88f, .91f},
                          {"Radio", .58f, .58f}, {"Horn", .58f, .75f},
                          {"Dive", .43f, .58f}, {"Surface", .43f, .75f},
                          {"Radio -", .43f, .58f}, {"Far", .43f, .58f},
                          {"Near", .43f, .75f}, {"Action", .58f, .58f}};
constexpr int RadioAction=6,HornAction=7,DiveAction=8,SurfaceAction=9,PreviousRadioAction=10;
constexpr int PowerFarAction=11,PowerNearAction=12,PowerCycleAction=13,ButtonCount=14;
bool powerButtonAvailable(int action, StorylandPsychicMode mode) {
  if(action==PowerCycleAction)return mode==StorylandPsychicMode::Akira;
  return mode==StorylandPsychicMode::Telekinesis||mode==StorylandPsychicMode::Akira;
}
int actionAt(float x, float y, bool driving, bool diveAvailable, bool diving, bool carouselEnabled,
    StorylandPsychicMode psychicMode) {
  for (int i=0;i<ButtonCount;++i) {
    if((i==RadioAction||i==HornAction||i==PreviousRadioAction)&&!driving)continue;
    if(i==PreviousRadioAction&&!carouselEnabled)continue;
    if(i==DiveAction&&!diveAvailable)continue;
    if(i==SurfaceAction&&(!diveAvailable||!diving))continue;
    if(i>=PowerFarAction&&(driving||diveAvailable||!powerButtonAvailable(i,psychicMode)))continue;
    if (std::fabs(x - buttons[i].x) < .065f &&
        std::fabs(y - buttons[i].y) < .065f)
      return i;
  }
  return -1;
}
void controls(std::map<SDL_FingerID, Finger> &fingers,
              StorylandPlayTestInput &input,
              StorylandPlayTestCameraInput &camera, bool *held, bool psychicLook,
              const StorylandAndroidLayout& layout) {
  for (auto &entry : fingers) {
    auto &finger = entry.second;
    if (finger.action >= 0) {
      held[finger.action] = true;
      continue;
    }
    const float dx = std::clamp((finger.x - finger.startX) * 7, -1.0f, 1.0f);
    const float dy = std::clamp((finger.startY - finger.y) * 7, -1.0f, 1.0f);
    if (finger.startX < .4f && finger.startY > .4f) {
      input.analogMovement = true;
      input.analogHorizontal = dx;
      input.analogForward = dy;
      input.left = dx < -.1f;
      input.right = dx > .1f;
      input.forward = dy > .1f;
      input.backward = dy < -.1f;
    } else if(psychicLook) {
      camera.yawDelta-=(finger.x-finger.sampledX)*layout.size.x*.16f;
      camera.pitchDelta+=(finger.y-finger.sampledY)*layout.size.y*.16f;
    } else {
      camera.left = dx < -.15f;
      camera.right = dx > .15f;
      camera.up = dy > .15f;
      camera.down = dy < -.15f;
    }
    finger.sampledX=finger.x;finger.sampledY=finger.y;
  }
  input.running = true;
  input.sprinting = held[4];
  input.handbrake = held[2];
}
void drawControls(const std::map<SDL_FingerID, Finger> &fingers, const StorylandAndroidLayout& layout,
                  bool driving, bool siren, bool diveAvailable, bool diving, bool carouselEnabled,
                  StorylandPsychicMode psychicMode, StorylandPsychicAction psychicAction, bool holding) {
  auto *draw = ImGui::GetForegroundDrawList();
  const auto size = layout.size;
  const auto origin = layout.origin;
  const ImVec2 pad{origin.x+size.x * .16f, origin.y+size.y * .76f};
  const float radius = size.y * .13f;
  draw->AddCircleFilled(pad, radius, IM_COL32(30, 15, 30, 100));
  draw->AddCircle(pad, radius, IM_COL32(240, 90, 160, 160), 48, 2);
  for (const auto &entry : fingers)
    if (entry.second.action < 0 && entry.second.startX < .4f &&
        entry.second.startY > .4f)
      draw->AddCircleFilled({origin.x+entry.second.x * size.x, origin.y+entry.second.y * size.y},
                            radius * .3f, IM_COL32(240, 90, 160, 200));
  for (int index=0;index<ButtonCount;++index) {
    if((index==RadioAction||index==HornAction||index==PreviousRadioAction)&&!driving)continue;
    if(index==PreviousRadioAction&&!carouselEnabled)continue;
    if(index==DiveAction&&!diveAvailable)continue;
    if(index==SurfaceAction&&(!diveAvailable||!diving))continue;
    if(index>=PowerFarAction&&(driving||diveAvailable||!powerButtonAvailable(index,psychicMode)))continue;
    const auto& button = buttons[index];
    ImVec2 center{origin.x+size.x * button.x, origin.y+size.y * button.y};
    draw->AddCircleFilled(center, size.y * .06f, IM_COL32(70, 20, 50, 180));
    draw->AddCircle(center, size.y * .06f, IM_COL32(240, 90, 160, 180), 32, 2);
    const bool dropping=holding&&(psychicMode==StorylandPsychicMode::Telekinesis||
        (psychicMode==StorylandPsychicMode::Akira&&psychicAction==StorylandPsychicAction::Lift));
    const char* powerAction=dropping?"Drop":psychicMode==StorylandPsychicMode::Pyrokinesis?"Ignite":
        psychicMode==StorylandPsychicMode::Telekinesis?"Lift":
        psychicAction==StorylandPsychicAction::BloodBurst?"Burst":storylandPsychicActionName(psychicAction);
    const char* label = !driving&&index==1&&psychicMode!=StorylandPsychicMode::None?powerAction:
        driving && index == 2 ? "Brake" : driving && index == 3 ? "Exit" :
        siren && index == HornAction ? "Siren" : button.label;
    const auto text = ImGui::CalcTextSize(label);
    draw->AddText({center.x - text.x * .5f, center.y - text.y * .5f},
                  IM_COL32_WHITE, label);
  }
}
} // namespace
extern "C" JNIEXPORT jfloat JNICALL
Java_org_reignsstudio_storyland_StorylandProgramMusic_nativeCreditsMusicPulse(
    JNIEnv* env,jclass,jbyteArray pcm,jint sampleRate,jint channels,jint bitsPerSample,
    jint playbackMilliseconds) {
    if (!pcm || sampleRate < 8000 || sampleRate > 192000 || channels < 1 || channels > 2 ||
        (bitsPerSample != 8 && bitsPerSample != 16) ||
        playbackMilliseconds < 0 || playbackMilliseconds > 220) return 0;
    const size_t frameBytes = size_t(channels)*size_t(bitsPerSample/8);
    const size_t byteCount = size_t(env->GetArrayLength(pcm));
    const size_t maximumFrames = size_t(sampleRate)*220u/1000u+1u;
    if (!byteCount || byteCount%frameBytes || byteCount > maximumFrames*frameBytes) return 0;
    jbyte* samples = env->GetByteArrayElements(pcm,nullptr);
    if (!samples) return 0;
    const StorylandCreditsPcmView view{reinterpret_cast<const uint8_t*>(samples),byteCount,
        uint32_t(sampleRate),uint16_t(channels),uint16_t(bitsPerSample)};
    const float pulse = storylandCreditsMusicPulse(view,uint32_t(playbackMilliseconds),false);
    env->ReleaseByteArrayElements(pcm,samples,JNI_ABORT);
    return pulse;
}

extern "C" JNIEXPORT void JNICALL
Java_org_reignsstudio_storyland_StorylandActivity_openGame(JNIEnv *env, jclass,
                                                           jstring path) {
  const char *value = env->GetStringUTFChars(path, nullptr);
  if (!value)
    return;
  {
    std::lock_guard<std::mutex> lock(requestMutex);
    requestedGame = value;
  }
  env->ReleaseStringUTFChars(path, value);
}

extern "C" JNIEXPORT void JNICALL
Java_org_reignsstudio_storyland_StorylandActivity_resourceImported(JNIEnv* env,jclass,jstring path,jint token,jstring name) {
    const char* value = env->GetStringUTFChars(path,nullptr);
    if (!value) return;
    const char* displayName = env->GetStringUTFChars(name,nullptr);
    { std::lock_guard<std::mutex> lock(requestMutex); importedResource=value; importedToken=token;importedResourceName=displayName?displayName:""; }
    if(displayName)env->ReleaseStringUTFChars(name,displayName);
    env->ReleaseStringUTFChars(path,value);
}

extern "C" JNIEXPORT void JNICALL
Java_org_reignsstudio_storyland_StorylandActivity_archiveImported(JNIEnv* env,jclass,jstring primary,jstring companion) {
    const char* input=env->GetStringUTFChars(primary,nullptr);
    if(!input)return;
    const char* attachment=companion?env->GetStringUTFChars(companion,nullptr):nullptr;
    {
        std::lock_guard<std::mutex> lock(requestMutex);
        requestedArchive=input;
        requestedCompanion=attachment?attachment:"";
    }
    if(attachment) env->ReleaseStringUTFChars(companion,attachment);
    env->ReleaseStringUTFChars(primary,input);
}

int main(int argc, char **argv) {
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0)
    return 1;
  SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  const auto createWindow=[]() {
    return SDL_CreateWindow("Storyland", 0, 0, 1280, 720,
        SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_ALLOW_HIGHDPI);
  };
  SDL_Window *window=createWindow();
  SDL_GLContext gl=window?SDL_GL_CreateContext(window):nullptr;
  if(!gl) {
    if(window)SDL_DestroyWindow(window);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,0);
    window=createWindow();
    gl=window?SDL_GL_CreateContext(window):nullptr;
  }
  if (!gl) {
    if(window)SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  SDL_GL_SetSwapInterval(1);
  std::string error;
  if (!storylandAndroidGlInitialize(error)) {
    SDL_Log("%s", error.c_str());
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  int width = 0, height = 0;
  SDL_GetWindowSize(window, &width, &height);
  const float initialDensity = std::clamp(phoneMetrics().density,1.f,4.f);
  ImFontConfig font; font.SizePixels=17*initialDensity;
  const auto fontPath = argc>1 ? std::filesystem::path(argv[1])/"StorylandUI.ttf" : std::filesystem::path("StorylandUI.ttf");
  std::error_code fontError;
  if (std::filesystem::is_regular_file(fontPath, fontError))
    io.FontDefault = io.Fonts->AddFontFromFileTTF(fontPath.string().c_str(),font.SizePixels,&font,storylandUnicodeGlyphRanges());
  if (!io.FontDefault) io.FontDefault = storylandAddUnicodeFont(font.SizePixels);
  ImFontConfig pixelConfig;
  pixelConfig.SizePixels=13;
  pixelConfig.OversampleH=pixelConfig.OversampleV=1;
  pixelConfig.PixelSnapH=true;
  ImFont* pixelFont=io.Fonts->AddFontDefault(&pixelConfig);
  float uiZoom = 1;
  ImGui::GetStyle() = storylandAndroidStyle(initialDensity);
  ImGui_ImplSDL2_InitForOpenGL(window, gl);
  ImGui_ImplOpenGL3_Init("#version 300 es");
  auto session = std::make_unique<StorylandLinuxSession>();
  StorylandLinuxRenderer renderer;
  StorylandLinuxAudio audio;
  StorylandLoadingPresentation loadingPresentation;
  StorylandGameMenu gameMenu;
  std::filesystem::path audioModePath;
  if(char* folder=SDL_GetPrefPath("Reigns Studios","Storyland")) {
    audioModePath=std::filesystem::u8path(folder)/"audio_mode.cfg";
    SDL_free(folder);
  }
  if(!audioModePath.empty()) {
    std::ifstream saved(audioModePath);
    int selected=int(StorylandAudioMode::Ps2);
    if(saved>>selected)audio.setMode(storylandAudioModeFromInt(selected));
  }
  const auto displayRoot=audioModePath.parent_path();
  audio.setUserTracksRoot(displayRoot);
  StorylandDisplaySettings displaySettings;
  StorylandPsychicControls psychicControls;
  if(!displayRoot.empty()) {
    std::string displayError;
    if(!displaySettings.load(storylandGameUserDirectory(displayRoot,true),displayError))
      SDL_Log("Display settings: %s",displayError.c_str());
    renderer.aspectRatio=displaySettings.aspectRatio;
    renderer.graphicsQuality=displaySettings.graphicsQuality;
    renderer.trails=displaySettings.trails;
    renderer.showWater=displaySettings.showWater;
  }
  int displayGame=-1;
  bool presentationDirty=true, presentationSynchronized=false;
  StorylandPlayFrameMode presentationMode=StorylandPlayFrameMode::Fps60;
  bool presentationUnlimited=false;
  int presentationDisplay=-1;
  StorylandSimulationCadence simulationCadence;
  StorylandPlayFrameMode simulationMode=displaySettings.frameMode;
  bool pendingJump=false, pendingInteract=false, pendingReload=false;
  bool pendingAim=false, pendingFire=false, pendingCameraCentre=false;
  bool pendingDive=false,pendingSurface=false;
  float pendingYaw=0,pendingPitch=0;
  bool powerMouseAim=false,powerMouseFire=false;
  float powerMouseYaw=0,powerMousePitch=0,powerMouseWheel=0;
  StorylandAndroidMovie movie;
  StorylandOpeningMovies<StorylandMoviePlayer> openingSequence;
  StorylandOpeningMovieSkipInput openingSkipInput;
  StorylandAndroidResources resources;
  StorylandAndroidLiveViewport liveViewport;
  StorylandAndroidPresentation studio;
  studio.showIntro(uint32_t(SDL_GetPerformanceCounter()));
  int programTrack=0;
  std::vector<std::filesystem::path> movies;
  bool movieVisible = false, startAfterMovie = false, moviePaused = false;
  std::future<LoadResult> loading;
  std::map<SDL_FingerID, Finger> fingers;
  StorylandCoopPanel coopPanel;
  StorylandPortableChat coopChat;
  bool quit = false, panels = true, background = false, previous[ButtonCount]{};
  const auto stopPlayForViewer = [&](bool frontendPending) {
    const bool wasPlayGame=(session->active()&&session->isPlayingGame())||frontendPending;
    const int nextShader=storylandShaderAfterPlayStop(renderer.shaderProfile(),wasPlayGame,session->vcs());
    audio.stop();
    session->stopGame();
    if(wasPlayGame&&session->loaded()&&renderer.shaderProfile()!=nextShader) {
      std::string shaderError;
      if(!renderer.setShaderProfile(nextShader,shaderError))
        error="Could not apply the PS2 graphics style: "+shaderError;
    }
  };
  StorylandPcKeyPress weaponSwitch, cameraCentre;
  StorylandVehicleSirenControls sirenControls;
  renderer.helpBindings.keyboard=false;
  SDL_GameController *controller = nullptr;
  for (int i = 0; i < SDL_NumJoysticks(); ++i)
    if (SDL_IsGameController(i)) {
      controller = SDL_GameControllerOpen(i);
      break;
    }
  if (argc > 1) {
    std::error_code ec;
    std::filesystem::current_path(argv[1], ec);
  }
  if (argc > 2) {
    std::lock_guard<std::mutex> lock(requestMutex);
    requestedGame = argv[2];
  }
  {std::ifstream preferences("storyland-ui.cfg"); if(preferences)preferences>>uiZoom;}
  const auto bind = [&]() {
    session->preloadWorldScene = [&](const auto &p, std::string &e) {
      return renderer.loadScene(*session, p, e);
    };
    session->cutsceneElapsedMilliseconds = [&](uint32_t ms) {
      audio.synchronize(*session);
      return audio.advance(ms);
    };
    session->currentRadioChannel = [&]() {
      return audio.currentRadioChannel(session->vcs());
    };
  };
  const auto refreshLoadingChapter = [&]() {
    if(!loadingPresentation.active()||!session->active()||!session->vcs())return;
    const auto& globals=session->program.active()?
        session->program.persistentSaveGlobals():session->mission.globals;
    loadingPresentation.setChapter(
        storylandReadVcsLoadingChapter(session->script.rawBytes(),globals).value_or(1));
  };
  const auto startPlay = [&](bool game) -> bool {
    bool started=false;
    gameMenu.close();
    audio.stop();
    error.clear();
    try {
      audio.setEnabled(false);
      loadingPresentation.start(session->gameRoot(),session->vcs(),renderer.pcShaderEnabled());
      if (game ? session->startGame(error) : session->startTest(error)) {
        refreshLoadingChapter();
        loadingPresentation.ready();
        started=true;
        panels = false;
        fingers.clear();
      } else {
        loadingPresentation.cancel();
        panels=true;
      }
    } catch (const std::bad_alloc &) {
      error = "Storyland ran out of memory and stopped the game.";
      loadingPresentation.cancel();
      session->stopGame();
      panels=true;
    } catch (const std::exception &exception) {
      error = exception.what();
      loadingPresentation.cancel();
      session->stopGame();
      panels=true;
    }
    return started;
  };
  const auto currentMovie = [&]() -> StorylandMoviePlayer* {
    return startAfterMovie ? openingSequence.current() : &movie;
  };
  const auto beginMovie = [&](const std::filesystem::path &path) {
    openingSequence.stop();
    openingSkipInput.reset();
    openingSkipInput.consume();
    startAfterMovie = false;
    studio.close();
    gameMenu.close();
    audio.stop();
    audio.setEnabled(false);
    audio.releaseOutput();
    session->paused = true;
    movie.open(path);
    movieVisible = true;
    moviePaused = false;
    fingers.clear();
  };
  const auto finishOpening = [&]() {
    gameMenu.showMain();
    panels=false;
    session->paused=true;
    fingers.clear();
    ImGui::SetWindowFocus(nullptr);
  };
  const auto finishMovie = [&]() {
    if (startAfterMovie && openingSequence.active()) {
      openingSequence.skip();
      openingSkipInput.consume();
      moviePaused = false;
      if (openingSequence.active()) return;
    }
    const bool finishedOpening = startAfterMovie;
    openingSequence.stop();
    movie.stop();
    movieVisible = startAfterMovie = moviePaused = false;
    openingSkipInput.finish();
    audio.setEnabled(true);
    fingers.clear();
    if (finishedOpening) finishOpening();
    else {
      panels = true;
      session->paused = session->active();
    }
  };
  const auto beginOpening = [&]() {
    gameMenu.close();
    movie.stop();
    openingSequence.stop();
    openingSkipInput.reset();
    openingSkipInput.consume();
    studio.close();
    setProgramMusic(0);
    programTrack = 0;
    session->stopGame();
    audio.stop();
    audio.setEnabled(false);
    audio.releaseOutput();
    bool pal = false;
    for (const auto& folder : storylandNativeGameFolders(session->gameRoot())) {
      std::error_code scanError;
      for (std::filesystem::directory_iterator entry(folder, scanError), end;
           !scanError && entry != end; entry.increment(scanError)) {
        auto name = entry->path().filename().u8string();
        std::transform(name.begin(), name.end(), name.begin(),
            [](unsigned char value) { return char(std::toupper(value)); });
        if (name.rfind("SLES", 0) == 0 || name.rfind("SCES", 0) == 0) pal = true;
      }
    }
    const auto resolveRetail = [&](std::string wanted) {
      if (session->archive.isPsp())
        return session->archive.resolveGameFile(wanted, storylandFindPspOpeningMovie(session->gameRoot(), wanted));
      const auto retailName = wanted;
      std::transform(wanted.begin(), wanted.end(), wanted.begin(),
          [](unsigned char value) { return char(std::tolower(value)); });
      std::filesystem::path fallback;
      for (const auto& file : movies) {
        auto name = file.filename().u8string();
        std::transform(name.begin(), name.end(), name.begin(),
            [](unsigned char value) { return char(std::tolower(value)); });
        if (name == wanted) { fallback = file; break; }
      }
      return session->archive.resolveGameFile(retailName, fallback);
    };
    openingSequence.begin(storylandResolveOpeningMovies(session->vcs(), pal,
        storylandPcShaderProfile(renderer.shaderProfile()), resolveRetail,
        bundledOpeningMovie, !session->archive.isPsp(),!session->vcs()&&session->archive.isPsp()?
            storylandLcsPspLegalCard(session->gameRoot(),pal,std::filesystem::path(session->missionGxt.sourcePath()).stem().string()):
            std::filesystem::path{}));
    startAfterMovie = movieVisible = openingSequence.active();
    moviePaused = false;
    session->paused = true;
    panels = false;
    fingers.clear();
    if (!movieVisible) {
      audio.setEnabled(true);
      finishOpening();
    }
  };
  bind();
  auto inputLayout=storylandAndroidLayout({float(width),float(height)},initialDensity,uiZoom,{0,0,0,0});
  auto previousTime = std::chrono::steady_clock::now();
  const auto startedAt = previousTime;
  double nextPresentation=0;
  int workspacePage = 0;
  int requestedWorkspacePage = -1;
  bool playGameDebugOnly = false;
  bool lcsPreferencesInitialized = false;
  bool lcsRadioPreference = false;
  bool lcsCrouchPreference = false;
  const auto saveDirectory=audioModePath.parent_path();
  const auto menuServices = [&]() {
    StorylandGameMenuServices services;
    services.artwork=renderer.frontendAssets();
    services.loaded=session->hasGameData();
    services.active=session->active()&&session->isPlayingGame();
    const auto* mapAssets=renderer.frontendAssets();
    if (session->active() && (session->vcs() || session->archive.isPsp() || session->runtime.extendedAndSaFeatures) &&
        mapAssets && mapAssets->radarGrid > 0 && mapAssets->radarTileSize > 0 &&
        !mapAssets->radarTiles.empty()) {
      services.setMapActive=[&](bool active) { session->runtime.pauseMap=active; };
      services.updateMap=[&]() {
        const auto* hud=renderer.frontendAssets();
        if (!hud || hud->radarGrid <= 0 || hud->radarTileSize <= 0) return;
        storylandGameMenuUpdateMap(session->runtime.pauseMapZoom,session->runtime.pauseMapPanX,
            session->runtime.pauseMapPanY,session->runtime.mapCollectibleLayer,
            session->runtime.pauseMapWaypoint,hud->radarWorldMinimum,hud->radarTileSize*hud->radarGrid,
            session->environment.invertedMap);
      };
    }
    services.vcsVisualGlow=services.loaded&&session->vcs();
    services.title=session->vcs()?"Grand Theft Auto: Vice City Stories":"Grand Theft Auto: Liberty City Stories";
    services.canSave=session->canSaveGame(&services.saveRestriction);
    services.frontendSound=[&](uint16_t event) {audio.playFrontendSound(*session,event);};
    services.newGame=[&](std::string& failure) {
      const bool started=startPlay(true);
      failure=error;
      if(started) {
        storylandSetNoWater(session->archive.nativeWorld(),session->runtime,session->active()&&displaySettings.noWater);
        session->runtime.hud=displaySettings.showHud;
        session->runtime.missionRoutesEnabled=displaySettings.missionRoutes;
        session->environment.missionAudioSubtitleEnabled=displaySettings.subtitles;
      }
      if(!started)gameMenu.showMain();
      return started;
    };
    services.resume=[&]() {
      gameMenu.close();
      panels=false;
      session->paused=false;
      session->runtime.paused=false;
      session->runtime.pauseMenu=false;
      session->runtime.pauseMap=false;
      session->runtime.pauseOptions=false;
      fingers.clear();
      ImGui::SetWindowFocus(nullptr);
    };
    services.returnToMain=[&]() {
      audio.stop();
      session->stopGame();
      panels=false;
      fingers.clear();
    };
    services.exitGame=[&]() {
      const bool frontendPending=!session->active()&&session->loaded();
      gameMenu.close();
      stopPlayForViewer(frontendPending);
      panels=true;
      workspacePage=0;
      playGameDebugOnly=false;
      fingers.clear();
      ImGui::SetWindowFocus(nullptr);
    };
    services.debug=[&]() {
      gameMenu.close();
      panels=true;
      session->paused=session->active();
      fingers.clear();
    };
    services.slotExists=[&](int slot) {return session->hasGameSaveSlot(saveDirectory,slot);};
    services.slotLabel=[](int) {return std::string("Saved game");};
    services.loadGame=[&](int slot,std::string& failure) {
      audio.stop();
      audio.setEnabled(false);
      loadingPresentation.start(session->gameRoot(),session->vcs(),renderer.pcShaderEnabled());
      if(!session->loadGameSlot(saveDirectory,slot,failure)) {
        loadingPresentation.cancel();
        audio.setEnabled(true);
        return false;
      }
      session->runtime.hud=displaySettings.showHud;
      session->environment.missionAudioSubtitleEnabled=displaySettings.subtitles;
      storylandSetNoWater(session->archive.nativeWorld(),session->runtime,displaySettings.noWater);
      refreshLoadingChapter();
      loadingPresentation.ready();
      panels=false;
      fingers.clear();
      return true;
    };
    services.saveGame=[&](int slot,std::string& failure) {
      return session->saveGameSlot(saveDirectory,slot,failure);
    };
    services.deleteGame=[&](int slot,std::string& failure) {
      return session->deleteGameSlot(saveDirectory,slot,failure);
    };
    services.finishSaveMenu=[&]() {
      session->environment.saveMenuRequested=false;
      session->environment.saveGameFinished=true;
    };
    services.retailSettings.sections=storylandPortableSettingsSections(
      std::vector<std::string>(StorylandPortableShaderNames.begin(),StorylandPortableShaderNames.end()),true);
    services.retailSettings.sourcePaths={session->gameRoot(),std::filesystem::path(session->archive.sourcePath())};
    services.retailSettings.inputEnabled=!coopPanel.open&&!coopChat.open&&
      !loadingPresentation.active()&&!openingSkipInput.blocksMenu();
    const auto retailSettingValue=[&](const StorylandFrontendElement& element) {
      const auto& hook=element.hook;
      if(hook=="HOOK_STORYLAND_AUDIO_STYLE")return int(audio.mode());
      if(hook=="HOOK_HUD_MODE")return int(displaySettings.showHud);
      if(hook=="HOOK_SHOW_SUBTITLES")return int(displaySettings.subtitles);
      if(hook=="HOOK_STORYLAND_MISSION_ROUTES")return int(displaySettings.missionRoutes);
      if(hook=="HOOK_STORYLAND_SHADER")return storylandShaderSelectionIndex(renderer.shaderProfile());
      if(hook=="HOOK_STORYLAND_ASPECT_RATIO")return int(displaySettings.aspectRatio);
      if(hook=="HOOK_TRAILS")return int(displaySettings.trails);
      if(hook=="HOOK_STORYLAND_FXAA")return int(displaySettings.graphicsQuality.fxaa);
      if(hook=="HOOK_STORYLAND_ANISOTROPY")return int(displaySettings.graphicsQuality.anisotropic16x);
      if(hook=="HOOK_STORYLAND_FRAME_MODE")return int(displaySettings.frameMode);
      if(hook=="HOOK_STORYLAND_FRAME_LIMITER")return int(displaySettings.disableFrameLimiter);
      return 0;
    };
    services.retailSettings.value=retailSettingValue;
    services.retailSettings.action=[&,retailSettingValue](const StorylandFrontendAction& action,
        const StorylandFrontendElement& element) {
      int next=0;
      if(!storylandRetailSettingsNextValue(action,element,retailSettingValue(element),next))return;
      const auto& hook=element.hook;
      bool saveDisplay=false;
      if(hook=="HOOK_STORYLAND_AUDIO_STYLE") {
        audio.setMode(storylandAudioModeFromInt(next));
        if(!audioModePath.empty()) {
          std::ofstream saved(audioModePath,std::ios::trunc);
          saved<<next<<"\n";
          saved.close();
          if(!saved)error="Could not save the audio mode.";
        }else error="The audio settings directory is unavailable.";
      }else if(hook=="HOOK_STORYLAND_SHADER") {
        renderer.setShaderProfile(StorylandPortableShaderProfiles[size_t(next)],error);
      }else if(hook=="HOOK_HUD_MODE") {
        displaySettings.showHud=next!=0;
        session->runtime.hud=displaySettings.showHud;
        saveDisplay=true;
      }else if(hook=="HOOK_SHOW_SUBTITLES") {
        displaySettings.subtitles=next!=0;
        session->environment.missionAudioSubtitleEnabled=displaySettings.subtitles;
        saveDisplay=true;
      }else if(hook=="HOOK_STORYLAND_MISSION_ROUTES") {
        displaySettings.missionRoutes=next!=0;
        session->runtime.missionRoutesEnabled=displaySettings.missionRoutes;
        saveDisplay=true;
      }else if(hook=="HOOK_STORYLAND_ASPECT_RATIO") {
        displaySettings.aspectRatio=StorylandAspectRatio(next);
        renderer.aspectRatio=displaySettings.aspectRatio;
        saveDisplay=true;
      }else if(hook=="HOOK_TRAILS") {
        displaySettings.trails=next!=0;
        renderer.trails=displaySettings.trails;
        saveDisplay=true;
      }else if(hook=="HOOK_STORYLAND_FXAA"||hook=="HOOK_STORYLAND_ANISOTROPY") {
        if(hook=="HOOK_STORYLAND_FXAA")displaySettings.graphicsQuality.fxaa=next!=0;
        else displaySettings.graphicsQuality.anisotropic16x=next!=0;
        renderer.graphicsQuality=displaySettings.graphicsQuality;
        saveDisplay=true;
      }else if(hook=="HOOK_STORYLAND_FRAME_MODE") {
        displaySettings.frameMode=StorylandPlayFrameMode(next);
        presentationDirty=true;
        saveDisplay=true;
      }else if(hook=="HOOK_STORYLAND_FRAME_LIMITER") {
        displaySettings.disableFrameLimiter=next!=0;
        presentationDirty=true;
        saveDisplay=true;
      }
      if(saveDisplay)displaySettings.save(
        storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
    };
    services.retailSettings.status=[&]() {
      if(!error.empty())return error;
      if(displaySettings.graphicsQuality.fxaa&&!renderer.fxaaStatus().empty())return renderer.fxaaStatus();
      if(displaySettings.graphicsQuality.anisotropic16x&&renderer.maximumAnisotropy()<16.0f) {
        if(renderer.maximumAnisotropy()<=1.0f)
          return std::string("Sharper angled textures are not supported on this device.");
        return std::string("This device supports texture filtering up to ")+
          std::to_string(int(renderer.maximumAnisotropy()))+"x.";
      }
      return std::string{};
    };
    services.drawSettings=[&]() {
      const auto saveDisplay=[&]() {
        displaySettings.save(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
      };
      if(ImGui::CollapsingHeader("Controller Setup")) {
        ImGui::TextWrapped("Touch controls, a connected gamepad, and keyboard input are supported.");
        ImGui::TextWrapped("Use the left stick to move and the right stick to control the camera.");
      }
      if(ImGui::CollapsingHeader("Audio Setup")) {
        int profile=int(audio.mode());
        if(ImGui::Combo("Audio style",&profile,"PC (Enhanced)\0PS2\0PSP\0")) {
          audio.setMode(storylandAudioModeFromInt(profile));
          if(!audioModePath.empty()) {
            std::ofstream saved(audioModePath,std::ios::trunc);
            saved<<profile<<"\n";
            saved.close();
            if(!saved)error="Could not save the audio mode.";
          } else error="The audio settings directory is unavailable.";
        }
      }
      if(ImGui::CollapsingHeader("Display Setup",ImGuiTreeNodeFlags_DefaultOpen)) {
        bool changed=ImGui::Checkbox("HUD",&displaySettings.showHud);
        changed|=ImGui::Checkbox("Subtitles",&displaySettings.subtitles);
        changed|=ImGui::Checkbox("Mission Routes",&displaySettings.missionRoutes);
        if(changed) {
          session->runtime.hud=displaySettings.showHud;
          session->runtime.missionRoutesEnabled=displaySettings.missionRoutes;
          session->environment.missionAudioSubtitleEnabled=displaySettings.subtitles;
          saveDisplay();
        }
        int shader=storylandShaderSelectionIndex(renderer.shaderProfile());
        if(ImGui::Combo("Shader",&shader,StorylandPortableShaderNames.data(),int(StorylandPortableShaderNames.size())))
          renderer.setShaderProfile(StorylandPortableShaderProfiles[size_t(shader)],error);
        int aspect=int(displaySettings.aspectRatio);
        if(ImGui::Combo("Aspect ratio",&aspect,StorylandAspectRatioNames,5)) {
          displaySettings.aspectRatio=StorylandAspectRatio(aspect);
          renderer.aspectRatio=displaySettings.aspectRatio;
          saveDisplay();
        }
        if(ImGui::Checkbox("Motion trails",&displaySettings.trails)) {
          renderer.trails=displaySettings.trails;
          saveDisplay();
        }
      }
      if(ImGui::CollapsingHeader("Advanced")) {
        const char* modes[]={"30 FPS","60 FPS","60 FPS + 120 Hz"};
        int selected=int(displaySettings.frameMode);
        if(ImGui::Combo("Frame rate",&selected,modes,3)) {
          displaySettings.frameMode=StorylandPlayFrameMode(selected);
          presentationDirty=true;
          saveDisplay();
        }
        if(ImGui::Checkbox("Disable Frame Limiter",&displaySettings.disableFrameLimiter)) {
          presentationDirty=true;
          saveDisplay();
        }
        if(storylandDrawGraphicsAdvancedOptions(displaySettings.graphicsQuality,
            renderer.maximumAnisotropy(),renderer.graphicsQualityApplies(),renderer.fxaaStatus())) {
          renderer.graphicsQuality=displaySettings.graphicsQuality;
          saveDisplay();
        }
      }
      if(!error.empty())ImGui::TextWrapped("%s",error.c_str());
    };
    storylandBindPortablePspMenu(services,*session,audio,displaySettings,
        storylandGameUserDirectory(displayRoot,session->vcs()),error);
    return services;
  };
  while (!quit) {
    session->runtime.ragdollEnabled=displaySettings.ragdollEnabled;
    session->runtime.psychicMode=displaySettings.psychicMode;
    session->runtime.psychicAction=displaySettings.psychicAction;
    if (!session->active() || !session->isPlayingGame()) playGameDebugOnly = false;
    if (!session->loaded()) lcsPreferencesInitialized = false;
    if (session->loaded() && !session->vcs()) {
      if (!lcsPreferencesInitialized) {
        lcsRadioPreference = session->runtime.radioCarouselEnabled;
        lcsCrouchPreference = session->runtime.extendedLcsCrouch;
        lcsPreferencesInitialized = true;
      }
      const auto effective=storylandLcsExtendedFeatures(session->runtime.extendedAndSaFeatures,
          lcsRadioPreference,lcsCrouchPreference,session->extendedCrouchAvailable);
      session->runtime.radioCarouselEnabled = effective.radio;
      session->runtime.extendedLcsCrouch = effective.crouch;
    }
    if(session->loaded()) {
      const bool noWater=session->active()&&displaySettings.noWater;
      if(session->archive.nativeWorld().waterEnabled==noWater)
        storylandSetNoWater(session->archive.nativeWorld(),session->runtime,noWater);
      const bool activeLava=session->active()&&displaySettings.waterIsLava;
      if(session->runtime.waterIsLava!=activeLava)
        storylandSetWaterIsLava(session->runtime,activeLava);
    }
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if((event.type==SDL_MOUSEBUTTONDOWN||event.type==SDL_MOUSEBUTTONUP)&&
          event.button.which!=SDL_TOUCH_MOUSEID) {
        const bool down=event.type==SDL_MOUSEBUTTONDOWN;
        if(event.button.button==SDL_BUTTON_RIGHT)powerMouseAim=down;
        if(event.button.button==SDL_BUTTON_LEFT)powerMouseFire=down;
      }
      if(event.type==SDL_MOUSEMOTION&&event.motion.which!=SDL_TOUCH_MOUSEID) {
        powerMouseYaw-=float(event.motion.xrel)*.16f;
        powerMousePitch+=float(event.motion.yrel)*.16f;
      }
      if(event.type==SDL_MOUSEWHEEL&&event.wheel.which!=SDL_TOUCH_MOUSEID)
        powerMouseWheel+=float(event.wheel.y)*(event.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1.0f:1.0f);
      if(event.type==SDL_WINDOWEVENT&&event.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
        powerMouseAim=powerMouseFire=false;
        powerMouseYaw=powerMousePitch=powerMouseWheel=0;
      }
      if (event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_TAB &&
          session->active() && session->isPlayingGame() && !gameMenu.open() && !movieVisible &&
          !studio.active() && !loadingPresentation.active() && !coopChat.open && !coopPanel.open &&
          !ImGui::GetIO().WantTextInput && (!session->paused || playGameDebugOnly)) {
        playGameDebugOnly = !playGameDebugOnly;
        panels = false;
        session->paused = playGameDebugOnly;
        fingers.clear();
        continue;
      }
      if (event.type == SDL_KEYDOWN && !event.key.repeat && playGameDebugOnly &&
          (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_AC_BACK) &&
          !ImGui::GetIO().WantTextInput) {
        playGameDebugOnly = false;
        session->paused = false;
        fingers.clear();
        continue;
      }
      if(event.type==SDL_KEYDOWN||
          (event.type==SDL_MOUSEBUTTONDOWN&&event.button.which!=SDL_TOUCH_MOUSEID))
        renderer.helpBindings.keyboard=true;
      else if(event.type==SDL_FINGERDOWN||event.type==SDL_CONTROLLERBUTTONDOWN||
          (event.type==SDL_CONTROLLERAXISMOTION&&std::abs(int(event.caxis.value))>12000))
        renderer.helpBindings.keyboard=false;
      if (event.type == SDL_KEYDOWN && !coopChat.open && !coopPanel.open &&
          !panels && !movieVisible && !studio.active() && !loadingPresentation.active() && session->active() &&
          !gameMenu.open() && !session->paused && session->coopNetwork().connected() &&
          !ImGui::GetIO().WantTextInput) {
        if (event.key.keysym.sym == SDLK_PAGEUP) { coopChat.pageUp(); continue; }
        if (event.key.keysym.sym == SDLK_PAGEDOWN) { coopChat.pageDown(); continue; }
        if (event.key.keysym.sym == SDLK_END) { coopChat.newest(); continue; }
        if (!event.key.repeat && (event.key.keysym.sym == SDLK_t ||
            event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER)) {
          coopChat.show(event.key.keysym.scancode);
          fingers.clear();
          continue;
        }
      }
      if (event.type == SDL_KEYDOWN && coopChat.open &&
          (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_AC_BACK)) {
        coopChat.close(event.key.keysym.scancode);
        fingers.clear();
        continue;
      }
      ImGui_ImplSDL2_ProcessEvent(&event);
      if (coopChat.open && (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP ||
          event.type == SDL_TEXTINPUT || event.type == SDL_TEXTEDITING ||
          event.type == SDL_CONTROLLERBUTTONDOWN || event.type == SDL_CONTROLLERBUTTONUP ||
          event.type == SDL_CONTROLLERAXISMOTION)) continue;
      if (event.type == SDL_QUIT)
        quit = true;
      if (event.type == SDL_APP_WILLENTERBACKGROUND) {
        background = true;
        if (auto* playing = currentMovie()) playing->pause(true);
        audio.setEnabled(false);
        fingers.clear();
      }
      if (event.type == SDL_APP_DIDENTERFOREGROUND) {
        background = false;
        audio.setEnabled(!movieVisible&&!studio.active()&&!loadingPresentation.active());
        if (auto* playing = currentMovie()) playing->pause(moviePaused);
        previousTime = std::chrono::steady_clock::now();
        simulationCadence.reset();
        presentationDirty=true;
      }
      if (event.type == SDL_RENDER_DEVICE_RESET) {
        loadingPresentation.releaseTexture();
        renderer.shutdown();
        resources.releasePreview();
        liveViewport.release();
        if (auto* playing = currentMovie()) playing->resetTexture();
        ImGui_ImplOpenGL3_DestroyDeviceObjects();
        storylandAndroidGlShutdown();
        if (!storylandAndroidGlInitialize(error))
          quit = true;
        else if (session->loaded())
          renderer.initialize(*session, error);
      }
      if (event.type == SDL_CONTROLLERDEVICEADDED && !controller &&
          SDL_IsGameController(event.cdevice.which))
        controller = SDL_GameControllerOpen(event.cdevice.which);
      if (event.type == SDL_CONTROLLERDEVICEREMOVED && controller &&
          !SDL_GameControllerGetAttached(controller)) {
        SDL_GameControllerClose(controller);
        controller = nullptr;
      }
      if(loadingPresentation.active()) {
        fingers.clear();
        continue;
      }
      if (event.type == SDL_KEYDOWN && !event.key.repeat &&
          (event.key.keysym.sym == SDLK_AC_BACK || event.key.keysym.sym == SDLK_ESCAPE) &&
          !io.WantTextInput && !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)) {
        if(gameMenu.open()) {
          gameMenu.back(menuServices());
          fingers.clear();
          continue;
        }
        if (coopPanel.open) {coopPanel.open=false;fingers.clear();continue;}
        if (studio.active()) {studio.close();fingers.clear();continue;}
        if (movieVisible) {
          if(event.key.keysym.sym==SDLK_AC_BACK) {
            moviePaused = !moviePaused;
            if (auto* playing = currentMovie()) playing->pause(moviePaused);
          }
          continue;
        }
        if(session->active()) {
          if(!session->environment.pauseMenuDisabled&&
              (!session->environment.widescreen||session->environment.allowPauseInWidescreen)) {
            panels=false;
            gameMenu.showPause();
            session->paused=true;
            session->runtime.pauseMenu=true;
          }
        } else panels=!panels;
        fingers.clear();
      }
      if(event.type==SDL_CONTROLLERBUTTONDOWN&&!movieVisible&&!studio.active()&&
          !io.WantTextInput&&!ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)) {
        if(event.cbutton.button==SDL_CONTROLLER_BUTTON_START&&session->active()) {
          if(gameMenu.open())gameMenu.back(menuServices());
          else if(!session->environment.pauseMenuDisabled&&
              (!session->environment.widescreen||session->environment.allowPauseInWidescreen)) {
            panels=false;
            gameMenu.showPause();
            session->paused=true;
            session->runtime.pauseMenu=true;
            fingers.clear();
          }
        } else if(event.cbutton.button==SDL_CONTROLLER_BUTTON_B&&gameMenu.open())
          gameMenu.back(menuServices());
      }
      if(studio.intro()&&event.type==SDL_KEYDOWN&&
          (event.key.keysym.sym==SDLK_ESCAPE||event.key.keysym.sym==SDLK_RETURN||event.key.keysym.sym==SDLK_SPACE))studio.close();
      if(event.type==SDL_FINGERDOWN||event.type==SDL_FINGERMOTION) {
        const auto screen=io.DisplaySize;
        const float x=(event.tfinger.x*screen.x-inputLayout.origin.x)/inputLayout.size.x;
        const float y=(event.tfinger.y*screen.y-inputLayout.origin.y)/inputLayout.size.y;
        if(event.type==SDL_FINGERDOWN&&!studio.active()&&!gameMenu.open()&&!panels&&!playGameDebugOnly&&!coopPanel.open&&!coopChat.open&&!movieVisible&&x>=0&&x<=1&&y>=inputLayout.toolbarHeight/inputLayout.size.y&&y<=1&&
            !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel))
            fingers[event.tfinger.fingerId]={x,y,x,y,actionAt(x,y,session->runtime.occupiedVehicle>=0,
                storylandAndroidDiveControlsAvailable(true,session->vcs(),session->runtime.extendedAndSaFeatures,
                    session->runtime.playerDivingAvailable,session->runtime.playerWater.active,
                    session->runtime.occupiedVehicle>=0),session->runtime.playerWater.diving,
                session->vcs()?session->runtime.extendedAndSaFeatures:session->runtime.radioCarouselEnabled,
                session->runtime.playerWater.active?StorylandPsychicMode::None:session->runtime.psychicMode),x,y};
        if(event.type==SDL_FINGERMOTION) {
            const auto found=fingers.find(event.tfinger.fingerId);
            if(found!=fingers.end()){found->second.x=x;found->second.y=y;}
        }
      }
      if (event.type == SDL_FINGERUP)
        fingers.erase(event.tfinger.fingerId);
    }
    if (background) {
      SDL_Delay(25);
      continue;
    }
    std::string path;
    resources.poll(exportFiles);
    std::string replacement,replacementName; int replacementToken = 0;
    {std::lock_guard<std::mutex> lock(requestMutex);replacement.swap(importedResource);replacementName.swap(importedResourceName);replacementToken=importedToken;}
    if (!replacement.empty()) {
        if(replacementToken==-1) {
          const bool frontendPending=!session->active()&&(startAfterMovie||gameMenu.open());
          openingSequence.stop();
          movie.stop();
          openingSkipInput.reset();
          movieVisible=startAfterMovie=moviePaused=false;
          gameMenu.close();
          stopPlayForViewer(frontendPending);panels=true;workspacePage=0;
        }
        resources.importFile(std::filesystem::u8path(replacement),replacementToken,replacementName);
    }
    std::string archivePath, companionPath;
    if (!studio.active() && !loading.valid() && !loadingPresentation.active() && !resources.busy()) {
      std::lock_guard<std::mutex> lock(requestMutex);
      path.swap(requestedGame);
      archivePath.swap(requestedArchive);
      companionPath.swap(requestedCompanion);
    }
    if (!archivePath.empty()) {
      const bool frontendPending=!session->active()&&(startAfterMovie||gameMenu.open());
      openingSequence.stop();
      movie.stop();
      openingSkipInput.reset();
      movieVisible=startAfterMovie=moviePaused=false;
      gameMenu.close();
      stopPlayForViewer(frontendPending);
      panels=true;
      workspacePage=0;
      fingers.clear();
      resources.openArchive(std::filesystem::u8path(archivePath),std::filesystem::u8path(companionPath));
    }
    if (!path.empty()) {
      gameMenu.close();
      openingSequence.stop();
      openingSkipInput.reset();
      movie.stop();
      movieVisible = startAfterMovie = moviePaused = false;
      movies.clear();
      resources.reset();
      workspacePage=0;
      audio.setEnabled(false);
      audio.stop();
      loadingPresentation.startOpening();
      renderer.shutdown();
      session = std::make_unique<StorylandLinuxSession>();
      bind();
      error.clear();
      panels = true;
      loading = std::async(std::launch::async, [path]() {
        LoadResult result;
        try {
          result.session = std::make_unique<StorylandLinuxSession>();
          if (!result.session->loadGame(std::filesystem::u8path(path),
                                        result.error,true))
            result.session.reset();
        } catch (const std::bad_alloc &) {
          result.error = "Storyland ran out of memory. The game "
                         "was not opened.";
          result.session.reset();
        } catch (const std::exception &e) {
          result.error = e.what();
          result.session.reset();
        }
        return result;
      });
    }
    if (loading.valid() && loading.wait_for(std::chrono::seconds(0)) ==
                               std::future_status::ready) {
      auto result = loading.get();
      error = result.error;
      if (result.session) {
        session = std::move(result.session);
        displayGame=-1;
        movies = movieFiles(session->gameRoot());
        bind();
        try {
          loadingPresentation.setProgress(.5f);
          loadingPresentation.start(session->gameRoot(),session->vcs(),renderer.pcShaderEnabled());
          if(renderer.initialize(*session,error))loadingPresentation.ready();
          else loadingPresentation.cancel();
        } catch (const std::exception &e) {
          error=e.what();
          loadingPresentation.cancel();
        }
      } else loadingPresentation.cancel();
    }
    const auto now = std::chrono::steady_clock::now();
    const float seconds = std::clamp(
        std::chrono::duration<float>(now - previousTime).count(), 0.f, .05f);
    previousTime = now;
    if(session->hasGameData()) {
      const int game=session->vcs()?1:0;
      if(game!=displayGame) {
        displayGame=game;
        std::string displayError;
        if(!displayRoot.empty() && !displaySettings.load(
             storylandGameUserDirectory(displayRoot,session->vcs()),displayError))
          SDL_Log("Display settings: %s",displayError.c_str());
        storylandLoadPortablePspPreferences(*session,displaySettings,
            storylandGameUserDirectory(displayRoot,session->vcs()));
        renderer.aspectRatio=displaySettings.aspectRatio;
        renderer.graphicsQuality=displaySettings.graphicsQuality;
        renderer.trails=displaySettings.trails;
        renderer.showWater=displaySettings.showWater;
        storylandSetNoWater(session->archive.nativeWorld(),session->runtime,session->active()&&displaySettings.noWater);
        session->runtime.hud=displaySettings.showHud;
        session->runtime.missionRoutesEnabled=displaySettings.missionRoutes;
        session->environment.missionAudioSubtitleEnabled=displaySettings.subtitles;
        presentationDirty=true;
        simulationCadence.reset();
      }
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    const auto metrics = phoneMetrics();
    const auto layout = storylandAndroidLayout(io.DisplaySize,metrics.density,uiZoom,metrics.safe);
    inputLayout=layout;
    const float unit = layout.unit;
    const auto frontendButton=[&](const char* label,float width=0) {
      return storylandFrontendButton(renderer.frontendAssets(),label,
          ImVec2(width>0?width*unit:0,38*unit));
    };
    ImGui::GetStyle() = storylandAndroidStyle(unit,resources.theme(session->archive));
    io.FontGlobalScale = unit/initialDensity;
    ImGui::NewFrame();
    static StorylandDebugLogUi debugLogUi;
    static StorylandDebugLogObserver debugLogObserver;
    constexpr bool showExperimentalEmulation=false;
    static bool scriptDebuggerOpen=false,scriptWasPaused=false,ps2ExperimentalOpen=false,pspExperimentalOpen=false;
    if(storylandScmDebugger.paused&&!scriptWasPaused)scriptDebuggerOpen=true;
    scriptWasPaused=storylandScmDebugger.paused;
    debugLogObserver.update(session->active(),session->vcs(),session->status(),
        session->mission.diagnostic,session->program.threadErrors(),{},error);
    ImGui::BeginDisabled(loadingPresentation.active());
    studio.advance(seconds);
    const float toolbarBottom = layout.origin.y+layout.toolbarHeight;
    const auto* movieKeys = SDL_GetKeyboardState(nullptr);
    const bool skipHeld = movieKeys[SDL_SCANCODE_RETURN] || movieKeys[SDL_SCANCODE_SPACE] ||
        movieKeys[SDL_SCANCODE_ESCAPE] || (controller &&
        (SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_START) ||
         SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_A)));
    const bool skipPressed = openingSkipInput.controllerPressed(skipHeld);
    if (movieVisible) {
      if (skipPressed && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId))
        finishMovie();
      if (movieVisible && startAfterMovie) {
        if (auto* playing = currentMovie()) playing->pause(moviePaused);
        if (!moviePaused) openingSequence.tick(1);
        if (!openingSequence.active()) finishMovie();
      } else if (movieVisible) {
        movie.update();
        if (!movie.active()) {
          if (!movie.completed()) error = movie.status();
          finishMovie();
        }
      }
    }
    bool liveWorldRequested=false;
    if (!studio.active() && !playGameDebugOnly) {
    const ImGuiWindowFlags workspaceFlags = ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|
        ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoDocking|
        ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse|ImGuiWindowFlags_MenuBar|
        ImGuiWindowFlags_NoBackground;
    ImGui::SetNextWindowPos(layout.origin);
    ImGui::SetNextWindowSize({layout.size.x,panels&&!movieVisible?layout.size.y:layout.toolbarHeight});
    ImGui::SetNextWindowScroll({0,0});
    ImGui::Begin("Storyland",nullptr,workspaceFlags);
    ImGui::GetWindowDrawList()->AddRectFilled(layout.origin,
        {layout.origin.x+layout.size.x,layout.origin.y+layout.toolbarHeight},IM_COL32(28,20,32,248));
    const bool shortWorkspace=layout.size.y/unit<340;
    bool messageRequested=false;
    static int pendingOpen = 0;
    StorylandAndroidWorkspaceState toolbar;
    toolbar.workspace=panels;
    toolbar.loaded=session->loaded();
    toolbar.hasGameData=session->hasGameData();
    toolbar.busy=loading.valid()||resources.busy();
    toolbar.active=session->active();
    toolbar.movie=movieVisible;
    toolbar.moviePaused=moviePaused;
    toolbar.menuOpen=gameMenu.open();
    toolbar.canPause=!session->environment.pauseMenuDisabled&&
        (!session->environment.widescreen||session->environment.allowPauseInWidescreen);
    toolbar.cutscene=session->active()&&session->environment.cutscene.playing;
    toolbar.coopConnected=session->coopNetwork().connected();
    const auto action=storylandDrawAndroidWorkspaceToolbar(toolbar,unit,layout.size.x);
    using WorkspaceAction=StorylandAndroidWorkspaceAction;
    const auto openPage=[&](int page) {
        workspacePage=page;
        requestedWorkspacePage=page;
        panels=true;
        if(session->active())session->paused=true;
        gameMenu.close();
        fingers.clear();
    };
    switch(action) {
    case WorkspaceAction::OpenGame: pendingOpen=1; break;
    case WorkspaceAction::OpenFile: pendingOpen=2; break;
    case WorkspaceAction::Resources: openPage(0); break;
    case WorkspaceAction::PlayOptions: openPage(1); break;
    case WorkspaceAction::Movies: openPage(2); break;
    case WorkspaceAction::Settings: openPage(3); break;
    case WorkspaceAction::ToggleWorkspace:
        if(panels&&session->active())menuServices().resume();
        else {gameMenu.close();panels=!panels;session->paused=panels&&session->active();fingers.clear();}
        break;
    case WorkspaceAction::PlayTest: startPlay(false); break;
    case WorkspaceAction::PlayGame: beginOpening(); break;
    case WorkspaceAction::Stop: {
        const bool frontendPending=!session->active()&&(startAfterMovie||gameMenu.open());
        gameMenu.close();
        if(movieVisible){openingSequence.stop();movie.stop();movieVisible=startAfterMovie=moviePaused=false;openingSkipInput.finish();audio.setEnabled(true);}
        stopPlayForViewer(frontendPending);panels=true;workspacePage=0;requestedWorkspacePage=0;
        break;
    }
    case WorkspaceAction::Resume: menuServices().resume(); break;
    case WorkspaceAction::Pause:
        gameMenu.showPause();panels=false;session->paused=true;session->runtime.pauseMenu=true;fingers.clear();break;
    case WorkspaceAction::SkipScene: session->requestCutsceneSkip();audio.synchronize(*session);break;
    case WorkspaceAction::PauseMovie: moviePaused=!moviePaused;if(auto* playing=currentMovie())playing->pause(moviePaused);break;
    case WorkspaceAction::SkipMovie: finishMovie();break;
    case WorkspaceAction::Coop: coopPanel.open=true;fingers.clear();break;
    case WorkspaceAction::Chat:
        coopPanel.open=false;panels=false;playGameDebugOnly=false;gameMenu.close();
        session->paused=false;coopChat.show();fingers.clear();break;
    case WorkspaceAction::Log: debugLogUi.open();break;
    case WorkspaceAction::ScriptDebugger: scriptDebuggerOpen=true;break;
    case WorkspaceAction::About: studio.showAbout();panels=true;session->paused=session->active();fingers.clear();break;
    case WorkspaceAction::Thanks: studio.showThanks();panels=true;session->paused=session->active();fingers.clear();break;
    case WorkspaceAction::Intro: {
        const auto studioMovie=bundledOpeningMovie("reigns_studio.pss");
        if(!studioMovie.empty())beginMovie(studioMovie);
        else {studio.showIntro(uint32_t(SDL_GetPerformanceCounter()));panels=true;session->paused=session->active();fingers.clear();}
        break;
    }
    case WorkspaceAction::None: break;
    }
    if(pendingOpen) {
        if(resources.modified())ImGui::OpenPopup("Unsaved files");
        else {if(pendingOpen==1)chooseGame();else chooseResource(-1);pendingOpen=0;}
    }
    ImGui::SetNextWindowSize({std::min(360*unit,std::max(1.0f,layout.size.x-24*unit)),0},ImGuiCond_Appearing);
    if(ImGui::BeginPopupModal("Unsaved files",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped("Save your changes before opening another file?");
        if(frontendButton("Keep editing")){pendingOpen=0;ImGui::CloseCurrentPopup();}
        if(frontendButton("Discard and open")){ImGui::CloseCurrentPopup();if(pendingOpen==1)chooseGame();else chooseResource(-1);pendingOpen=0;}
        ImGui::EndPopup();
    }
    if(panels&&!movieVisible) {
        if(messageRequested)ImGui::OpenPopup("Storyland message");
        ImGui::Separator();
        const float footerHeight=shortWorkspace?0:30*unit;
        const auto beginPage=[&](const char* label,int page){
            if(shortWorkspace)return workspacePage==page;
            const ImGuiTabItemFlags flags=requestedWorkspacePage==page?ImGuiTabItemFlags_SetSelected:0;
            const bool open=ImGui::BeginTabItem(label,nullptr,flags);if(open)workspacePage=page;return open;
        };
        const auto endPage=[&](){if(!shortWorkspace)ImGui::EndTabItem();};
        if(shortWorkspace||ImGui::BeginTabBar("Pages",ImGuiTabBarFlags_FittingPolicyScroll)) {
            if(beginPage("Resources",0)) {
                if((!session->hasGameData()&&!resources.standalone())||loading.valid()) {
                    ImGui::BeginChild("Welcome",{0,-footerHeight});
                    storylandFrontendText(renderer.frontendAssets(),"Open a game folder or file.");
                    if (!loading.valid() && !resources.status().empty())
                        ImGui::TextWrapped("%s", resources.status().c_str());
                    if (loading.valid()) ImGui::TextUnformatted("Opening game files...");
                    if (!loading.valid() && frontendButton("Open game folder")) chooseGame();
                    if (!loading.valid() && frontendButton("Open file")) chooseResource(-1);
                    ImGui::EndChild();
                } else {
                    ImGui::PushStyleColor(ImGuiCol_ChildBg,ImVec4(0,0,0,0));
                    ImGui::BeginChild("Files",{0,-footerHeight});
                    ImGui::PopStyleColor();
                    const auto orbitWorld=[&](float dx,float dy) {
                        auto& camera=session->camera;
                        if(session->environment.camera.active || session->environment.cutscene.playing)return;
                        if(!camera.initialized) {
                            const auto& player=session->playerPosition;
                            camera.target={player.x,player.y,player.z+1.0f};
                            camera.eye={player.x-4.0f,player.y-6.0f,player.z+3.0f};
                            camera.stringEye=camera.eye;
                            camera.initialized=true;
                        }
                        const float x=camera.eye.x-camera.target.x;
                        const float y=camera.eye.y-camera.target.y;
                        const float z=camera.eye.z-camera.target.z;
                        const float radius=std::hypot(x,y,z);
                        if(!std::isfinite(radius)||radius<.01f)return;
                        const float yaw=std::atan2(y,x)-dx*.008f;
                        const float pitch=std::clamp(std::atan2(z,std::hypot(x,y))+dy*.008f,-1.45f,1.45f);
                        const float horizontal=radius*std::cos(pitch);
                        camera.eye={camera.target.x+horizontal*std::cos(yaw),
                            camera.target.y+horizontal*std::sin(yaw),camera.target.z+radius*std::sin(pitch)};
                        camera.stringEye=camera.eye;
                        camera.yaw=std::atan2(camera.target.y-camera.eye.y,camera.target.x-camera.eye.x)*57.295779513f;
                        camera.pitch=pitch*57.295779513f;
                    };
                    const auto liveTexture=[&](int viewportWidth,int viewportHeight)->ImTextureID {
                        if(!liveViewport.prepare(viewportWidth,viewportHeight))return ImTextureID{};
                        liveWorldRequested=true;
                        return (ImTextureID)(intptr_t)liveViewport.texture();
                    };
                    resources.draw(session->archive,session->active(),std::filesystem::current_path(),layout,
                        chooseResource,session->loaded(),orbitWorld,liveTexture);
                    ImGui::EndChild();
                }
                endPage();
            }
            if(beginPage("Play",1)) {
                ImGui::BeginChild("Play settings",{0,-footerHeight});
                ImGui::TextUnformatted("PLAY");
                if(frontendButton("Log"))debugLogUi.open();
                if(frontendButton("Script Debugger"))scriptDebuggerOpen=true;
                storylandDrawPortableWorldOutliner(*session);
                storylandDrawPortableLiveRuntimeInspector(*session);
                if(session->active()&&frontendButton("Resume game"))menuServices().resume();
                if(StorylandPlayOptionsSection section{"Visibility layers",false}) {
                    ImGui::Checkbox("World objects",&storylandEditorVisibility.worldGeometry);
                    ImGui::Checkbox("Vehicles",&storylandEditorVisibility.vehicles);
                    ImGui::Checkbox("Effects",&storylandEditorVisibility.effects);
                    ImGui::Checkbox("Native paths",&storylandEditorVisibility.paths);
                }
                if(StorylandPlayOptionsSection section{"Debug View",false}) {
                    ImGui::Checkbox("Collisions",&storylandEditorVisibility.collision);
                    ImGui::Checkbox("Bounding Spheres",&storylandEditorVisibility.boundingSpheres);
                    ImGui::Checkbox("Traffic Paths",&storylandEditorVisibility.trafficPaths);
                    ImGui::Checkbox("Road Detection Paths",&storylandEditorVisibility.roadDetectionPaths);
                }
                if(StorylandPlayOptionsSection section{"World",false,true}) {
                    ImGui::Checkbox("Inverted Map",&session->environment.invertedMap);
                    if(ImGui::Checkbox("No Water",&displaySettings.noWater)) {
                        if(session->loaded())storylandSetNoWater(session->archive.nativeWorld(),session->runtime,session->active()&&displaySettings.noWater);
                        displaySettings.save(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
                    }
                    if(ImGui::Checkbox("Water is Lava",&displaySettings.waterIsLava)) {
                        storylandSetWaterIsLava(session->runtime,session->active()&&displaySettings.waterIsLava);
                        displaySettings.save(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
                    }
                    renderer.drawEnvironmentControls(*session);
                }
                if(session->loaded()&&session->vcs()) {
                    if(StorylandPlayOptionsSection section{"Player movement",false,true}) {
                        ImGui::Checkbox("Extended + SA Features",&session->runtime.extendedAndSaFeatures);
                        ImGui::TextWrapped("While swimming, use Dive and Surface on screen, or the controller D-pad down and up.");
                    }
                } else if (session->loaded()) {
                    if(StorylandPlayOptionsSection section{"Player movement",false,true}) {
                        ImGui::Checkbox("Extended + SA Features", &session->runtime.extendedAndSaFeatures);
                        ImGui::Checkbox("Extended + SA Radio", &lcsRadioPreference);
                        ImGui::BeginDisabled(!session->extendedCrouchAvailable);
                        ImGui::Checkbox("SA Crouch", &lcsCrouchPreference);
                        ImGui::EndDisabled();
                    }
                }
                if(StorylandPlayOptionsSection section{"Powers and ragdolls",false,true}) {
                    if(storylandDrawPsychicOptions(displaySettings,false,true)) {
                        session->runtime.ragdollEnabled=displaySettings.ragdollEnabled;
                        session->runtime.psychicMode=displaySettings.psychicMode;
                        session->runtime.psychicAction=displaySettings.psychicAction;
                        displaySettings.save(storylandGameUserDirectory(displayRoot,
                            session->hasGameData()?session->vcs():true),error);
                    }
                }
                if(StorylandPlayOptionsSection section{"Pedestrians",false,true}) {
                    ImGui::Checkbox("Aggressive Pedestrians",&session->runtime.aggressivePedestrians);
                    bool zombiePedestrians=session->runtime.zombiePedestrians;
                    ImGui::BeginDisabled(!session->loaded()||!session->vcs());
                    if(ImGui::Checkbox("Zombie Pedestrians",&zombiePedestrians)) {
                        std::string optionError;
                        session->setZombiePedestrians(zombiePedestrians,optionError);
                    }
                    ImGui::EndDisabled();
                }
                if(StorylandPlayOptionsSection section{"Vehicles",false,true})
                    storylandDrawVehicleOptions(session->runtime,false);
                if(StorylandPlayOptionsSection section{"Cheats",false})
                    storylandDrawCheatOptions(session->runtime,session->active()&&session->vcs(),false);
                if(session->active()&&!session->isPlayingGame()) {
                    if(StorylandPlayOptionsSection section{"Test objects",false}) {
                        storylandDrawSessionSceneBookmarks(*session,storylandGameUserDirectory(displayRoot,session->vcs()));
                        static StorylandTestObjectEditorUi objectEditor;
                        objectEditor.draw(session->environment,session->playerPosition,
                            [&](int32_t model,std::string& failure) {
                                return session->prepareTestObjectModel(model,failure);
                            });
                    }
                }
                if(StorylandPlayOptionsSection section{"Co-op",false}) {
                    storylandCoopFriendlyFireMenu(session->coopNetwork(), session->environment.coopFriendlyFire, false);
                    if(frontendButton("Host or join"))coopPanel.open=true;
                    ImGui::BeginDisabled(!session->coopNetwork().connected());
                    if(frontendButton("Chat")) {
                        coopPanel.open=false;
                        panels=false;
                        playGameDebugOnly=false;
                        gameMenu.close();
                        session->paused=false;
                        coopChat.show();
                        fingers.clear();
                    }
                    ImGui::EndDisabled();
                }
                if(StorylandPlayOptionsSection section{"Controls",false}) {
                    ImGui::TextWrapped("Choose Game or Test from Play. Your files stay open when you return.");
                    ImGui::TextWrapped("Use the left pad to move or drive. Drag to turn the camera. Use the buttons on the right to aim, fire, jump, enter, run or reload.");
                    ImGui::TextWrapped("Press Back to return. Keyboard and controller are supported.");
                }
                if(session->active()&&!session->mission.diagnostic.empty())ImGui::TextWrapped("%s",session->mission.diagnostic.c_str());
                ImGui::EndChild();endPage();
            }
            if(beginPage("Movies",2)) {
                ImGui::BeginChild("Movie browser",{0,-footerHeight});
                ImGui::TextUnformatted("GAME MOVIES");
                if(movies.empty())ImGui::TextWrapped("No PSS or PMF movies found.");
                for(const auto& file:movies)if(ImGui::Selectable(file.filename().string().c_str(),false,0,{0,44*unit})){startAfterMovie=false;beginMovie(file);break;}
                ImGui::EndChild();endPage();
            }
            if(beginPage("Settings",3)) {
                ImGui::BeginChild("Settings",{0,-footerHeight});
                ImGui::TextUnformatted("DISPLAY");
                ImGui::TextUnformatted("Shader");
                ImGui::SetNextItemWidth(std::min(300*unit,ImGui::GetContentRegionAvail().x));
                int shaderSelection=storylandShaderSelectionIndex(renderer.shaderProfile());
                if(ImGui::Combo("##Shader",&shaderSelection,StorylandPortableShaderNames.data(),
                    int(StorylandPortableShaderNames.size())))
                    renderer.setShaderProfile(StorylandPortableShaderProfiles[size_t(shaderSelection)],error);
                const char* frameModes[]={"30 FPS","60 FPS","60 FPS + 120 Hz"};
                int frameMode=int(displaySettings.frameMode);
                if(ImGui::Combo("Frame rate",&frameMode,frameModes,3)) {
                    displaySettings.frameMode=StorylandPlayFrameMode(frameMode);
                    displaySettings.save(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
                    presentationDirty=true;
                }
                if(ImGui::Checkbox("Disable Frame Limiter",&displaySettings.disableFrameLimiter)) {
                    displaySettings.save(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
                    presentationDirty=true;
                }
                if(ImGui::IsItemHovered())ImGui::SetTooltip(
                    "Allow more frames per second. Gameplay keeps its selected speed.");
                ImGui::Checkbox("Bounding boxes",&renderer.showBounds);
                if(ImGui::Checkbox("Show water",&displaySettings.showWater)) {
                    renderer.showWater=displaySettings.showWater;
                    displaySettings.save(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true),error);
                }
                if(ImGui::BeginMenu("Model effects")) {
                    storylandMeshEffectMenu(renderer.meshEffects,session->animationSeconds());ImGui::EndMenu();
                }
                ImGui::Separator();
                ImGui::TextUnformatted("AUDIO");
                if (session->loaded() && ImGui::Button("Rescan User Tracks")) {
                    const size_t count=audio.rescanUserTracks(*session);
                    error=std::to_string(count)+" supported User Tracks files found.";
                }
                int audioProfile=int(audio.mode());
                ImGui::SetNextItemWidth(std::min(300*unit,ImGui::GetContentRegionAvail().x));
                if(ImGui::Combo("Audio style",&audioProfile,"PC (Enhanced)\0PS2\0PSP\0")) {
                    audio.setMode(storylandAudioModeFromInt(audioProfile));
                    if(!audioModePath.empty()) {
                        std::ofstream saved(audioModePath,std::ios::trunc);
                        saved<<audioProfile<<"\n";
                        saved.close();
                        if(!saved)error="Could not save the audio mode.";
                    } else error="The audio settings directory is unavailable.";
                }
                ImGui::TextWrapped("PC (Enhanced): extra clarity. PS2: original sound. "
                    "PSP: softer treble and narrower stereo.");
                ImGui::TextUnformatted("Interface size");
                ImGui::SetNextItemWidth(std::min(300*unit,ImGui::GetContentRegionAvail().x));
                ImGui::SliderFloat("##Interface size",&uiZoom,.8f,1.3f,"%.2fx");
                if(ImGui::IsItemDeactivatedAfterEdit()){std::ofstream preferences("storyland-ui.cfg");preferences<<uiZoom;}

                ImGui::Separator();ImGui::TextUnformatted("Storyland " STORYLAND_VERSION " - Android");
                if(frontendButton("About Storyland"))studio.showAbout();
                if(frontendButton("Special Thanks"))studio.showThanks();

                ImGui::EndChild();endPage();
            }
            if(!shortWorkspace)ImGui::EndTabBar();
        }
        requestedWorkspacePage=-1;
        const std::string status=!error.empty()?error:!resources.status().empty()?resources.status():session->status();
        if(!shortWorkspace&&!error.empty()) {
            if(ImGui::SmallButton("Details"))ImGui::OpenPopup("Storyland message");ImGui::SameLine();
        }
        if (!shortWorkspace && (session->loaded() || resources.standalone()))
            ImGui::TextDisabled("%s", status.empty() ? "Ready" : status.c_str());
        if(ImGui::BeginPopupModal("Storyland message",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+std::min(layout.size.x*.75f,480*unit));ImGui::TextUnformatted(error.c_str());ImGui::PopTextWrapPos();
            if(frontendButton("Close"))ImGui::CloseCurrentPopup();ImGui::EndPopup();
        }
    }
    ImGui::End();
    }
    if (playGameDebugOnly && session->active() && session->isPlayingGame()) {
        ImGui::SetNextWindowSize({std::min(520.f*unit, layout.size.x*.9f),
            std::min(550.f*unit, layout.size.y*.9f)}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Debug tools")) {
            if(frontendButton("Log"))debugLogUi.open();
            ImGui::SameLine();
            if(frontendButton("Script Debugger"))scriptDebuggerOpen=true;
            if(StorylandPlayOptionsSection section{"Debug View",false}) {
                ImGui::Checkbox("Collisions",&storylandEditorVisibility.collision);
                ImGui::Checkbox("Bounding Spheres",&storylandEditorVisibility.boundingSpheres);
                ImGui::Checkbox("Traffic Paths",&storylandEditorVisibility.trafficPaths);
                ImGui::Checkbox("Road Detection Paths",&storylandEditorVisibility.roadDetectionPaths);
            }
            ImGui::TextWrapped("%s",session->status().c_str());
            if(frontendButton("Resume game")) {
                playGameDebugOnly=false;
                session->paused=false;
                fingers.clear();
            }
        }
        ImGui::End();
    }
    if(!movieVisible&&!studio.active()&&!gameMenu.open()) {
        const bool wasComposing=coopChat.open;
        coopPanel.draw(*session,coopChat,unit);
        if(!wasComposing&&coopChat.open) {
            panels=false;
            playGameDebugOnly=false;
            session->paused=false;
            fingers.clear();
        }
    }
    if(!movieVisible&&!studio.active()&&!gameMenu.open()) {
        const auto chatView=storylandFitView(int(io.DisplaySize.x),int(io.DisplaySize.y),renderer.aspectRatio);
        const ImVec2 chatOrigin{std::max(float(chatView.x),layout.origin.x),
            std::max(float(chatView.y),toolbarBottom)};
        const ImVec2 chatSize{
            std::max(1.0f,std::min(float(chatView.x+chatView.width),layout.origin.x+layout.size.x)-chatOrigin.x),
            std::max(1.0f,std::min(float(chatView.y+chatView.height),layout.origin.y+layout.size.y)-chatOrigin.y)};
        coopChat.draw(session->coopNetwork(),unit,{chatOrigin,chatSize});
    }
    ImGui::EndDisabled();
    if(!movieVisible&&!studio.active()&&!loadingPresentation.active()) {
      if(session->active()&&session->environment.saveMenuRequested&&!gameMenu.scriptedSave()) {
        gameMenu.showSave(true);
        session->paused=true;
        panels=false;
        fingers.clear();
      }
      ImGui::BeginDisabled(openingSkipInput.blocksMenu());
      gameMenu.draw(menuServices());
      ImGui::EndDisabled();
    }
    refreshLoadingChapter();
    const bool loadingFrame=loadingPresentation.beginFrame();
    audio.setEnabled(!movieVisible&&!studio.active()&&!loadingFrame);
    StorylandPlayTestInput input;
    StorylandPlayTestCameraInput camera;
    bool held[ButtonCount]{};
    const auto* keys=SDL_GetKeyboardState(nullptr);
    const bool inputEnabled=!loadingFrame&&!studio.active()&&!panels&&!coopPanel.open&&!coopChat.blocksGameInput()&&
        !ImGui::GetIO().WantTextInput&&!movieVisible&&!openingSkipInput.blocksMenu()&&!gameMenu.open()&&session->active()&&!session->paused&&
        !background&&(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)!=0;
    const bool keyboardEnabled=inputEnabled&&!ImGui::GetIO().WantCaptureKeyboard;
    camera.suspended=!inputEnabled;
    camera.activity=inputEnabled&&(!fingers.empty()||
        (keyboardEnabled&&std::any_of(keys,keys+SDL_NUM_SCANCODES,[](Uint8 key){return key!=0;})));
    if(weaponSwitch.update(keys[SDL_SCANCODE_Q]!=0,keyboardEnabled))
      storylandCyclePlayerWeapon(session->runtime);
    camera.refocus=cameraCentre.update(keys[SDL_SCANCODE_B]!=0,keyboardEnabled&&
        session->environment.cameraControlEnabled&&session->runtime.occupiedVehicle<0&&
        session->environment.remoteVehicle<0&&session->environment.remoteControl.vehicle<0);
    uint8_t pspShoulders=0;
    bool padHandbrake=false;
    if (inputEnabled) {
      const bool driving = session->runtime.occupiedVehicle >= 0;
      const bool motorcycle = storylandControlledVehicleIsMotorcycle(session->runtime);
      const auto touchPowerMode=!driving&&!session->runtime.playerWater.active?
          session->runtime.psychicMode:StorylandPsychicMode::None;
      controls(fingers,input,camera,held,touchPowerMode!=StorylandPsychicMode::None,layout);
      const bool diveAvailable=storylandAndroidDiveControlsAvailable(true,session->vcs(),
          session->runtime.extendedAndSaFeatures,session->runtime.playerDivingAvailable,
          session->runtime.playerWater.active,driving);
      drawControls(fingers,layout,driving,storylandPlayerVehicleHasSiren(session->runtime),
          diveAvailable,session->runtime.playerWater.diving,
          session->vcs()?session->runtime.extendedAndSaFeatures:session->runtime.radioCarouselEnabled,
          touchPowerMode,session->runtime.psychicAction,session->runtime.psychicState.holding);
      const auto touchPedals = input.vehiclePedalPressures();
      const auto movementKeys = storylandPcMovementKeys(driving, motorcycle,
          keyboardEnabled && keys[SDL_SCANCODE_W], keyboardEnabled && keys[SDL_SCANCODE_S],
          keyboardEnabled && keys[SDL_SCANCODE_UP], keyboardEnabled && keys[SDL_SCANCODE_DOWN],
          keyboardEnabled && keys[SDL_SCANCODE_KP_9], keyboardEnabled && keys[SDL_SCANCODE_KP_6]);
      input.forward |= movementKeys.forward;
      input.backward |= movementKeys.backward;
      input.bikeLean = movementKeys.bikeLean;
      if (motorcycle) {
        input.acceleratorPressure = std::max(int(touchPedals[0]), movementKeys.forward ? 255 : 0);
        input.brakePressure = std::max(int(touchPedals[1]), movementKeys.backward ? 255 : 0);
      }
      if (keyboardEnabled) {
        input.left |= keys[SDL_SCANCODE_A];
        input.right |= keys[SDL_SCANCODE_D];
        input.sprinting |= keys[SDL_SCANCODE_LSHIFT];
        held[0] |= keys[SDL_SCANCODE_E];
        held[1] |= keys[SDL_SCANCODE_G];
        held[2] |= keys[SDL_SCANCODE_SPACE];
        held[3] |= keys[SDL_SCANCODE_F];
        held[5] |= !driving && keys[SDL_SCANCODE_R];
        held[RadioAction] |= driving && keys[SDL_SCANCODE_R];
        held[RadioAction] |= driving && keys[SDL_SCANCODE_RIGHTBRACKET];
        held[PreviousRadioAction] |= driving && keys[SDL_SCANCODE_LEFTBRACKET];
        held[HornAction] |= driving && keys[SDL_SCANCODE_H];
      }
      if (controller) {
        float x =
            SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX) /
            32767.f;
        float y =
            -SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY) /
            32767.f;
        const bool swapPad=session->vcs()&&session->archive.isPsp()&&session->pspPreferences.swapAnalogueAndDpad;
        if(swapPad) {
          x=float(SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_RIGHT))-
              float(SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_LEFT));
          y=float(SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_UP))-
              float(SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_DOWN));
        }
        if (std::hypot(x, y) > .18f) {
          input.analogMovement = true;
          input.analogHorizontal = x;
          input.left = x < -.1f;
          input.right = x > .1f;
          if (motorcycle) {
            const float lean = std::fabs(y) > .18f ? std::clamp(y, -1.0f, 1.0f) : 0;
            if (std::fabs(lean) > std::fabs(input.bikeLean)) input.bikeLean = lean;
          } else {
            input.analogForward = y;
            input.forward = y > .1f;
            input.backward = y < -.1f;
          }
        }
        int rx = SDL_GameControllerGetAxis(controller,
                                           SDL_CONTROLLER_AXIS_RIGHTX),
            ry = SDL_GameControllerGetAxis(controller,
                                           SDL_CONTROLLER_AXIS_RIGHTY);
        camera.left = rx < -5000;
        camera.right = rx > 5000;
        camera.up = ry < -5000;
        camera.down = ry > 5000;
        if(touchPowerMode!=StorylandPsychicMode::None) {
          camera.left=camera.right=camera.up=camera.down=false;
          camera.yawDelta-=std::abs(rx)>5000?float(rx)/32767.0f*105.0f*seconds:0;
          camera.pitchDelta+=std::abs(ry)>5000?float(ry)/32767.0f*63.0f*seconds:0;
        }
        const int leftTrigger = std::max(0, int(SDL_GameControllerGetAxis(
            controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT)));
        const int rightTrigger = std::max(0, int(SDL_GameControllerGetAxis(
            controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT)));
        if (motorcycle) {
          input.acceleratorPressure = std::max(input.acceleratorPressure,
              int(std::lround(float(rightTrigger) * 255.0f / 32767.0f)));
          input.brakePressure = std::max(input.brakePressure,
              int(std::lround(float(leftTrigger) * 255.0f / 32767.0f)));
          input.forward = input.acceleratorPressure > 0;
          input.backward = input.brakePressure > 0;
          input.analogForward = float(input.forward) - float(input.backward);
        } else {
          held[0] |= leftTrigger > 5000;
          held[1] |= rightTrigger > 5000;
        }
        held[2] |=
            SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_X);
        held[3] |=
            SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_Y);
        input.sprinting |=
            SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_A);
        held[5] |=
            SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_B);
        held[RadioAction] |= driving && SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        const bool carouselEnabled=session->vcs()?session->runtime.extendedAndSaFeatures:session->runtime.radioCarouselEnabled;
        held[PreviousRadioAction] |= driving && carouselEnabled && !swapPad && SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        held[RadioAction] |= driving && carouselEnabled && !swapPad && SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        if(driving&&session->vcs()&&session->archive.isPsp()) {
          const bool left=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_LEFTSHOULDER)!=0;
          const bool right=SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)!=0;
          pspShoulders=uint8_t(int(left)+2*int(right));
          const auto pedals=input.vehiclePedalPressures();
          padHandbrake=session->pspPreferences.vehicleHandbrake(right,pedals[0]>0,pedals[1]>0);
        } else held[HornAction] |= driving && SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
      }
      input.handbrake = held[2]||padHandbrake;
    }
    const bool physicalPowerMouse=inputEnabled&&session->runtime.psychicMode!=StorylandPsychicMode::None&&
        session->runtime.occupiedVehicle<0&&!session->runtime.playerWater.active&&
        (!io.WantCaptureMouse||SDL_GetRelativeMouseMode()==SDL_TRUE);
    if(physicalPowerMouse) {
      held[0]|=powerMouseAim;
      held[1]|=powerMouseFire;
      if(held[0]) {camera.yawDelta+=powerMouseYaw;camera.pitchDelta+=powerMousePitch;}
    }
    const bool capturePowerMouse=physicalPowerMouse&&powerMouseAim;
    if((SDL_GetRelativeMouseMode()==SDL_TRUE)!=capturePowerMouse)
      SDL_SetRelativeMouseMode(capturePowerMouse?SDL_TRUE:SDL_FALSE);
    StorylandPsychicControlFrame psychicFrame;
    psychicFrame.mode=session->runtime.psychicMode;
    psychicFrame.enabled=inputEnabled&&session->environment.control&&
        session->environment.cameraControlEnabled&&!session->environment.camera.active&&
        !session->environment.cutscene.playing&&session->runtime.health>0&&
        session->runtime.occupiedVehicle<0&&session->environment.remoteVehicle<0&&
        session->environment.remoteControl.vehicle<0&&!session->runtime.playerWater.active;
    psychicFrame.aim=held[0];psychicFrame.fire=held[1];
    psychicFrame.cancel=keyboardEnabled&&keys[SDL_SCANCODE_X];
    psychicFrame.previousAction=(keyboardEnabled&&keys[SDL_SCANCODE_LEFTBRACKET])||
        (controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_LEFT));
    psychicFrame.nextAction=held[PowerCycleAction]||(keyboardEnabled&&keys[SDL_SCANCODE_RIGHTBRACKET])||
        (controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
    const bool powerFar=held[PowerFarAction]||
        (controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_UP));
    const bool powerNear=held[PowerNearAction]||
        (controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_DOWN));
    psychicFrame.depthAxis=float(powerFar)-float(powerNear);
    psychicFrame.depthSteps=physicalPowerMouse?powerMouseWheel:0;
    psychicFrame.yawDelta=camera.yawDelta;
    psychicFrame.pitchDelta=camera.pitchDelta;
    const bool psychicAiming=psychicControls.update(psychicFrame,seconds);
    camera.activity|=psychicAiming;
    powerMouseYaw=powerMousePitch=powerMouseWheel=0;
    if(psychicControls.consumesFire()) {held[1]=false;pendingFire=false;}
    if(psychicAiming) {
      held[0]=held[1]=held[5]=false;
      pendingAim=pendingFire=pendingReload=false;
      camera.refocus=false;
      if(session->vcs()&&session->archive.isPsp()&&session->pspPreferences.swapAnalogueAndDpad) {
        input.analogMovement=false;
        input.forward=keyboardEnabled&&keys[SDL_SCANCODE_W];
        input.backward=keyboardEnabled&&keys[SDL_SCANCODE_S];
        input.left=keyboardEnabled&&keys[SDL_SCANCODE_A];
        input.right=keyboardEnabled&&keys[SDL_SCANCODE_D];
      }
    }
    const bool hornHeld=held[HornAction]||keys[SDL_SCANCODE_H]||
        (controller&&!(session->vcs()&&session->archive.isPsp())&&
            SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))||
        std::any_of(fingers.begin(),fingers.end(),[](const auto& entry){return entry.second.action==HornAction;});
    const bool diveAvailable=storylandAndroidDiveControlsAvailable(inputEnabled,session->vcs(),
        session->runtime.extendedAndSaFeatures,session->runtime.playerDivingAvailable,
        session->runtime.playerWater.active,session->runtime.occupiedVehicle>=0);
    const auto diveControls=storylandAndroidDiveControls(diveAvailable,session->runtime.playerWater.diving,
        held[DiveAction],held[SurfaceAction],keyboardEnabled&&(keys[SDL_SCANCODE_LCTRL]||keys[SDL_SCANCODE_RCTRL]),
        keyboardEnabled&&keys[SDL_SCANCODE_SPACE],
        controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_DOWN),
        controller&&SDL_GameControllerGetButton(controller,SDL_CONTROLLER_BUTTON_DPAD_UP));
    try {
      audio.setVehicleHornHeld(sirenControls.update(session->runtime,hornHeld,
          inputEnabled&&session->active(),seconds));
      if(!loadingFrame&&held[RadioAction]&&!previous[RadioAction])audio.cycleRadio(*session,1);
      if(!loadingFrame&&held[PreviousRadioAction]&&!previous[PreviousRadioAction])audio.cycleRadio(*session,-1);
      const double coopTime=std::chrono::duration<double>(now-startedAt).count();
      if (!loadingFrame&&!movieVisible&&!studio.active()) {
        audio.synchronize(*session);
        audio.advanceSilently(seconds);
      }
      session->camera.aspectRatio =
          io.DisplaySize.x / std::max(1.f, io.DisplaySize.y);
      const bool wasActive = session->active();
      if (session->environment.invertedMap) storylandInvertPlayControls(input,camera);
      if(simulationMode!=displaySettings.frameMode) {
        simulationMode=displaySettings.frameMode;
        simulationCadence.reset();
      }
      if(!inputEnabled) {
        pendingJump=pendingInteract=pendingReload=pendingAim=pendingFire=pendingCameraCentre=false;
        pendingDive=pendingSurface=false;
        pendingYaw=pendingPitch=0;
        psychicControls.clear();
      } else {
        pendingJump|=held[2]&&!previous[2];
        pendingInteract|=held[3]&&!previous[3];
        pendingReload|=held[5]&&!previous[5];
        pendingAim|=held[0];pendingFire|=held[1];
        pendingCameraCentre|=camera.refocus;
        pendingDive|=diveControls.dive;
        pendingSurface|=diveControls.surface;
        pendingYaw+=camera.yawDelta;pendingPitch+=camera.pitchDelta;
      }
      const bool canAdvance=!loadingFrame&&!movieVisible&&!studio.active();
      const bool advancing=canAdvance&&session->active();
      const float simulationSeconds=advancing?
          float(simulationCadence.advance(seconds,displaySettings.frameMode)):seconds;
      if(!advancing)simulationCadence.reset();
      if(canAdvance&&simulationSeconds>0) {
        session->updateCoop(coopTime);
        input.psychic=psychicControls.consume();
        if(session->environment.invertedMap)input.psychic.yawDelta=-input.psychic.yawDelta;
        camera.yawDelta=pendingYaw;camera.pitchDelta=pendingPitch;
        camera.refocus|=pendingCameraCentre;
        session->runtime.playerDiveDown=pendingDive;
        session->runtime.playerDiveUp=pendingSurface;
        session->runtime.aeroLowScreenDroplets=renderer.shaderProfile()==12;
        session->runtime.aeroUltraHighScreenDroplets=
            renderer.shaderProfile()==StorylandUltraHighShaderProfile;
        session->tick(simulationSeconds,input,camera,pendingJump,pendingInteract,
                      pendingAim,pendingFire,pendingReload,nullptr,pspShoulders);
        if(displaySettings.psychicAction!=session->runtime.psychicAction) {
          displaySettings.psychicAction=session->runtime.psychicAction;
          displaySettings.save(storylandGameUserDirectory(displayRoot,session->vcs()),error);
        }
        session->publishCoop(coopTime);
        pendingJump=pendingInteract=pendingReload=pendingAim=pendingFire=pendingCameraCentre=false;
        pendingDive=pendingSurface=false;
        pendingYaw=pendingPitch=0;
      }
      if (wasActive && !session->active()) {
        panels = true;
        fingers.clear();
      }
      if (!loadingFrame&&!movieVisible&&!studio.active())
        audio.synchronize(*session);
      if(psychicAiming&&session->runtime.psychicInput.aim)
        storylandDrawPsychicAim(session->runtime.psychicMode,session->runtime.psychicAction,
            session->runtime.psychicState.holding,session->runtime.psychicState.status,true);
      SDL_GL_GetDrawableSize(window, &width, &height);
      glViewport(0, 0, width, height);
      glClearColor(.06f, .035f, .055f, 1);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      renderer.geometryAoTargetFps=displaySettings.frameMode==StorylandPlayFrameMode::Fps30?30:60;
      renderer.performance.enabled=debugLogUi.isOpen();
      if (session->loaded() && !loading.valid() && !loadingFrame && !movieVisible&&!studio.active()) {
        if(liveWorldRequested&&liveViewport.begin()) {
          const bool showHud=session->runtime.hud;
          session->runtime.hud=false;
          try {renderer.draw(*session,liveViewport.width(),liveViewport.height());}
          catch(...) {session->runtime.hud=showHud;liveViewport.end();throw;}
          session->runtime.hud=showHud;
          liveViewport.end();
        } else renderer.draw(*session, width, height);
      }
    } catch (const std::bad_alloc &) {
      error = "Storyland ran out of memory and stopped the game.";
      gameMenu.close();
      audio.stop();
      session->stopGame();
      panels = true;
    } catch (const std::exception &e) {
      error = e.what();
      gameMenu.close();
      audio.stop();
      session->stopGame();
      panels = true;
    }
    std::copy(held, held + ButtonCount, previous);
    auto *presentation = ImGui::GetBackgroundDrawList();
    const auto size = io.DisplaySize;
    if (session->environment.widescreen) {
      presentation->AddRectFilled({0, toolbarBottom},
                                  {size.x, size.y * .12f}, IM_COL32_BLACK);
      presentation->AddRectFilled({0, size.y * .88f}, size, IM_COL32_BLACK);
    }
    if (session->environment.cutscene.playing) {
      if (const auto *subtitle = session->cutscene.scene().subtitleAt(
              session->environment.cutscene.elapsedMilliseconds)) {
        const float fontSize = std::max(18.f, size.y / 32),
                    textWidth = size.x * .82f;
        const auto extent = ImGui::GetFont()->CalcTextSizeA(
            fontSize, textWidth, textWidth, subtitle->text.c_str());
        const ImVec2 origin{(size.x - extent.x) * .5f,
                            size.y * .87f - extent.y};
        presentation->AddText(ImGui::GetFont(), fontSize,
                              {origin.x + 2, origin.y + 2}, IM_COL32_BLACK,
                              subtitle->text.c_str(), nullptr, textWidth);
        presentation->AddText(ImGui::GetFont(), fontSize, origin,
                              IM_COL32_WHITE, subtitle->text.c_str(), nullptr,
                              textWidth);
      }
    }
    if (!session->runtime.entryError.empty() &&
        session->runtime.elapsed < session->runtime.entryErrorUntil) {
      const float width = std::max(40.f, size.x - 32.f);
      auto *font = ImGui::GetFont();
      const float fontSize = std::max(17.f, size.y / 33.f);
      const auto extent = font->CalcTextSizeA(fontSize, width, width,
          session->runtime.entryError.c_str());
      const ImVec2 position{(size.x - extent.x) * .5f,
          size.y * .78f};
      ImGui::GetForegroundDrawList()->AddText(font, fontSize,
          {position.x + 1, position.y + 1}, IM_COL32_BLACK,
          session->runtime.entryError.c_str(), nullptr, width);
      ImGui::GetForegroundDrawList()->AddText(font, fontSize,
          position, IM_COL32(255,190,190,255),
          session->runtime.entryError.c_str(), nullptr, width);
    }
    if (session->runtime.entryFade > 0)
      presentation->AddRectFilled(
          {0, toolbarBottom}, size,
          IM_COL32(
              0, 0, 0,
              int(std::clamp(session->runtime.entryFade, 0.f, 1.f) * 255)));
    const auto fade=session->presentationFade();
    if(fade[3])presentation->AddRectFilled({0,toolbarBottom},io.DisplaySize,
        IM_COL32(fade[0],fade[1],fade[2],fade[3]));
    if (movieVisible) {
      const float top = toolbarBottom;
      presentation->AddRectFilled({0, top}, size, IM_COL32_BLACK);
      const auto* playing = currentMovie();
      if (playing && playing->texture()) {
        const float aspect = startAfterMovie ?
            openingSequence.currentDisplayAspect(playing->displayAspect()) : playing->displayAspect();
        const auto frame = storylandOpeningMoviePresentation(size.x, size.y - top, aspect);
        if (frame.margins)
          presentation->AddImage(ImTextureID(playing->texture()), {0, top}, size,
              {frame.background.left, frame.background.top},
              {frame.background.right, frame.background.bottom}, IM_COL32(56, 56, 56, 255));
        const auto& bounds = frame.foreground;
        presentation->AddImage(ImTextureID(playing->texture()),
            {size.x * bounds.left, top + (size.y - top) * bounds.top},
            {size.x * bounds.right, top + (size.y - top) * bounds.bottom});
      } else if (!startAfterMovie||!storylandDrawLcsPspLegalCard(presentation,renderer.frontendAssets(),
          openingSequence.currentLegalCard(),{0,top},size)) {
        const auto status = startAfterMovie ? openingSequence.status() : movie.status();
        presentation->AddText({20, top + 20}, IM_COL32_WHITE,
            status.empty() ? "Preparing movie..." : status.c_str());
      }
    }
    if(studio.active())studio.draw(layout,pixelFont,programMusicError(),
        studio.musicTrack()==2?programMusicPulse():0.f);
    if(programTrack!=studio.musicTrack()) {
        programTrack=studio.musicTrack();
        setProgramMusic(programTrack);
    }
    if(loadingFrame) {
      loadingPresentation.draw(loading.valid()?"Opening game data...":"Preparing game...");
    }
    if(debugLogUi.isOpen()) {
      StorylandGraphicsLogStats stats;stats.backend="OpenGL ES";stats.width=width;stats.height=height;
      const auto* device=glGetString(GL_RENDERER);if(device)stats.device=reinterpret_cast<const char*>(device);
      for(size_t stage=0;stage<StorylandRenderPerformance::Count;++stage)
        stats.stages.emplace_back(StorylandRenderPerformance::displayNames[stage],renderer.performance.milliseconds[stage]);
      stats.counts={{"World placements",renderer.performance.placements},{"Actors",renderer.performance.actors}};
      debugLogUi.setGraphics(stats);
    }
    debugLogUi.draw(storylandGameUserDirectory(displayRoot,session->hasGameData()?session->vcs():true));
    storylandDrawScmDebugger(scriptDebuggerOpen,session->program,session->mission,session->script);
    if(showExperimentalEmulation) {
        storylandDrawPs2Experimental(ps2ExperimentalOpen,session?session->gameRoot():std::filesystem::path{});
        storylandDrawPspExperimental(pspExperimentalOpen);
    }
    ImGui::Render();
    if(io.WantTextInput&&!SDL_IsTextInputActive())SDL_StartTextInput();
    else if(!io.WantTextInput&&SDL_IsTextInputActive())SDL_StopTextInput();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    const int display=SDL_GetWindowDisplayIndex(window);
    const auto mode=session->active()?displaySettings.frameMode:StorylandPlayFrameMode::Fps60;
    const bool unlimited=session->active()&&displaySettings.disableFrameLimiter;
    if(presentationDirty||display!=presentationDisplay||mode!=presentationMode||
       unlimited!=presentationUnlimited) {
      presentationDirty=false;presentationDisplay=display;presentationMode=mode;
      presentationUnlimited=unlimited;
      SDL_DisplayMode displayMode{};
      const int refresh=SDL_GetCurrentDisplayMode(display,&displayMode)==0?displayMode.refresh_rate:0;
      const int interval=storylandPresentationSwapInterval(mode,refresh,unlimited);
      const int requested=unlimited?0:(interval>0?interval:1);
      const bool accepted=SDL_GL_SetSwapInterval(requested)==0;
      presentationSynchronized=interval>0&&accepted&&SDL_GL_GetSwapInterval()==interval;
      if(!accepted&&!unlimited)SDL_GL_SetSwapInterval(1);
      nextPresentation=std::chrono::duration<double>(std::chrono::steady_clock::now()-startedAt).count();
    }
    SDL_GL_SwapWindow(window);
    if(!quit&&!unlimited) {
      const double completed=std::chrono::duration<double>(std::chrono::steady_clock::now()-startedAt).count();
      nextPresentation=storylandNextPresentationTime(nextPresentation,completed,
          storylandPresentationFrameSeconds(mode,false),presentationSynchronized);
      if(!presentationSynchronized)
        std::this_thread::sleep_until(startedAt+std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<double>(nextPresentation)));
    }
  }
  if (loading.valid())
    loading.wait();
  loadingPresentation.cancel();
  resources.reset();
  liveViewport.release();
  setProgramMusic(0);
  openingSequence.stop();
  movie.stop();
  audio.stop();
  renderer.shutdown();
  session.reset();
  if (controller)
    SDL_GameControllerClose(controller);
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplSDL2_Shutdown();
  ImGui::DestroyContext();
  storylandAndroidGlShutdown();
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
