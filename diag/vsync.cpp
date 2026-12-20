// Measures the vsync rate SteamVR observes and the compositor's frame cadence.
#include <openvr/openvr.h>
#include <chrono>
#include <cstdio>
#include <thread>
using namespace vr;
int main() {
  EVRInitError err;
  IVRSystem *s = VR_Init(&err, VRApplication_Background);
  if (!s) { fprintf(stderr, "init %d\n", err); return 1; }
  ETrackedPropertyError pe;
  printf("Prop_DisplayFrequency_Float: %.3f\n", s->GetFloatTrackedDeviceProperty(0, Prop_DisplayFrequency_Float, &pe));
  float secs; uint64_t c0, c1;
  s->GetTimeSinceLastVsync(&secs, &c0);
  auto t0 = std::chrono::steady_clock::now();
  std::this_thread::sleep_for(std::chrono::seconds(5));
  s->GetTimeSinceLastVsync(&secs, &c1);
  double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  printf("vsync counter rate: %.3f Hz (%llu in %.3f s)\n", (c1 - c0) / dt, (unsigned long long)(c1 - c0), dt);

  IVRCompositor *comp = (IVRCompositor *)VR_GetGenericInterface(IVRCompositor_Version, &err);
  if (comp) {
    Compositor_FrameTiming ft[128];
    ft[0].m_nSize = sizeof(Compositor_FrameTiming);
    uint32_t n = comp->GetFrameTimings(ft, 128);
    if (n > 1) {
      double span = ft[n - 1].m_flSystemTimeInSeconds - ft[0].m_flSystemTimeInSeconds;
      printf("compositor frames: %u over %.3f s -> %.3f fps; frame index %u..%u\n", n, span, (n - 1) / span, ft[0].m_nFrameIndex, ft[n - 1].m_nFrameIndex);
      printf("last frame: presents=%u mispresented=%u dropped=%u vsyncsReady=%u vsyncsToFirstView=%u\n",
             ft[n - 1].m_nNumFramePresents, ft[n - 1].m_nNumMisPresented, ft[n - 1].m_nNumDroppedFrames,
             ft[n - 1].m_nNumVSyncsReadyForUse, ft[n - 1].m_nNumVSyncsToFirstView);
    } else printf("GetFrameTimings returned %u\n", n);
  } else printf("no compositor interface: %d\n", err);
  VR_Shutdown();
}
