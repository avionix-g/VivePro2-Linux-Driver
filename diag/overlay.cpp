// Head-locked side-by-side stereo overlay at a distance where parallax is negligible.
// Usage: vp2-overlay <png> <half_angle_deg>
// The PNG holds the left eye's image in its left half and the right eye's in its right half;
// each half spans +-half_angle_deg horizontally.
#include <openvr/openvr.h>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace vr;

static volatile sig_atomic_t stop = 0;

int main(int argc, char **argv) {
  if (argc != 3) { fprintf(stderr, "usage: %s <png> <half_angle_deg>\n", argv[0]); return 2; }
  const float distance = 1000.f;
  float width = 2 * distance * tanf(atof(argv[2]) * (float)M_PI / 180);
  EVRInitError err;
  if (!VR_Init(&err, VRApplication_Overlay)) { fprintf(stderr, "VR_Init: %s\n", VR_GetVRInitErrorAsEnglishDescription(err)); return 1; }
  IVROverlay *ov = VROverlay();
  VROverlayHandle_t h;
  EVROverlayError e = ov->CreateOverlay("vivepro2.diag", "VIVE Pro 2 diagnostics", &h);
  if (e) { fprintf(stderr, "CreateOverlay: %s\n", ov->GetOverlayErrorNameFromEnum(e)); return 1; }
  ov->SetOverlayFlag(h, VROverlayFlags_SideBySide_Parallel, true);
  if ((e = ov->SetOverlayFromFile(h, argv[1]))) { fprintf(stderr, "SetOverlayFromFile: %s\n", ov->GetOverlayErrorNameFromEnum(e)); return 1; }
  ov->SetOverlayWidthInMeters(h, width);
  HmdMatrix34_t m = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, -distance}}};
  ov->SetOverlayTransformTrackedDeviceRelative(h, k_unTrackedDeviceIndex_Hmd, &m);
  ov->SetOverlaySortOrder(h, 1000);
  ov->ShowOverlay(h);
  signal(SIGINT, [](int) { stop = 1; });
  signal(SIGTERM, [](int) { stop = 1; });
  fprintf(stderr, "showing %s (%.1f m wide at %.0f m); Ctrl-C to quit\n", argv[1], width, distance);
  while (!stop) {
    VREvent_t ev;
    while (ov->PollNextOverlayEvent(h, &ev, sizeof ev))
      if (ev.eventType == VREvent_Quit) stop = 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  ov->DestroyOverlay(h);
  VR_Shutdown();
}
