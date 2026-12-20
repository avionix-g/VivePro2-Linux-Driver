// Dumps the HMD display model as SteamVR's clients see it, as JSON on stdout.
// Read-only: connects as a background app, renders nothing.
#include <openvr/openvr.h>
#include <cmath>
#include <cstdio>
#include <string>

using namespace vr;

static std::string str_prop(IVRSystem *s, ETrackedDeviceProperty p) {
  char buf[512] = {};
  ETrackedPropertyError e;
  s->GetStringTrackedDeviceProperty(k_unTrackedDeviceIndex_Hmd, p, buf, sizeof buf, &e);
  return e == TrackedProp_Success ? buf : "";
}

static void float_prop(IVRSystem *s, const char *name, ETrackedDeviceProperty p) {
  ETrackedPropertyError e;
  float v = s->GetFloatTrackedDeviceProperty(k_unTrackedDeviceIndex_Hmd, p, &e);
  if (e == TrackedProp_Success) printf("    \"%s\": %.7g,\n", name, v);
  else printf("    \"%s\": null,\n", name);
}

int main(int argc, char **argv) {
  bool query = argc > 1 && std::string(argv[1]) == "query";
  int grid = argc > 1 && !query ? atoi(argv[1]) : 17;
  EVRInitError err;
  IVRSystem *s = VR_Init(&err, VRApplication_Background);
  if (!s) {
    fprintf(stderr, "VR_Init: %s\n", VR_GetVRInitErrorAsEnglishDescription(err));
    return 1;
  }
  // query: stdin lines "<0|1> u v" -> stdout "r.u r.v g.u g.v b.u b.v"
  if (query) {
    int e;
    float u, v;
    while (scanf("%d %f %f", &e, &u, &v) == 3) {
      DistortionCoordinates_t d;
      s->ComputeDistortion(e ? Eye_Right : Eye_Left, u, v, &d);
      printf("%.9g %.9g %.9g %.9g %.9g %.9g\n", d.rfRed[0], d.rfRed[1], d.rfGreen[0], d.rfGreen[1], d.rfBlue[0], d.rfBlue[1]);
      fflush(stdout);
    }
    VR_Shutdown();
    return 0;
  }
  IVRExtendedDisplay *ext = (IVRExtendedDisplay *)VR_GetGenericInterface(IVRExtendedDisplay_Version, &err);
  if (!ext) { fprintf(stderr, "no IVRExtendedDisplay: %d\n", err); return 1; }

  printf("{\n  \"props\": {\n");
  printf("    \"model\": \"%s\",\n", str_prop(s, Prop_ModelNumber_String).c_str());
  printf("    \"serial\": \"%s\",\n", str_prop(s, Prop_SerialNumber_String).c_str());
  printf("    \"tracking_system\": \"%s\",\n", str_prop(s, Prop_TrackingSystemName_String).c_str());
  float_prop(s, "user_ipd_m", Prop_UserIpdMeters_Float);
  float_prop(s, "head_to_eye_depth_m", Prop_UserHeadToEyeDepthMeters_Float);
  float_prop(s, "display_hz", Prop_DisplayFrequency_Float);
  float_prop(s, "lens_center_left_u", Prop_LensCenterLeftU_Float);
  float_prop(s, "lens_center_left_v", Prop_LensCenterLeftV_Float);
  float_prop(s, "lens_center_right_u", Prop_LensCenterRightU_Float);
  float_prop(s, "lens_center_right_v", Prop_LensCenterRightV_Float);
  printf("    \"_\": null\n  },\n");

  uint32_t rw, rh;
  s->GetRecommendedRenderTargetSize(&rw, &rh);
  int32_t wx, wy;
  uint32_t ww, wh;
  ext->GetWindowBounds(&wx, &wy, &ww, &wh);
  printf("  \"recommended_render_target\": [%u, %u],\n", rw, rh);
  printf("  \"window\": [%d, %d, %u, %u],\n", wx, wy, ww, wh);

  printf("  \"eyes\": {\n");
  for (int ei = 0; ei < 2; ei++) {
    EVREye eye = ei == 0 ? Eye_Left : Eye_Right;
    printf("    \"%s\": {\n", ei == 0 ? "left" : "right");

    uint32_t vx, vy, vw, vh;
    ext->GetEyeOutputViewport(eye, &vx, &vy, &vw, &vh);
    printf("      \"viewport\": [%u, %u, %u, %u],\n", vx, vy, vw, vh);

    float l, r, t, b;
    s->GetProjectionRaw(eye, &l, &r, &t, &b);
    printf("      \"projection_raw\": {\"left\": %.7g, \"right\": %.7g, \"top\": %.7g, \"bottom\": %.7g},\n", l, r, t, b);
    printf("      \"fov_deg\": {\"left\": %.4f, \"right\": %.4f, \"top\": %.4f, \"bottom\": %.4f},\n",
           atanf(l) * 57.29578f, atanf(r) * 57.29578f, atanf(t) * 57.29578f, atanf(b) * 57.29578f);

    HmdMatrix34_t m = s->GetEyeToHeadTransform(eye);
    printf("      \"eye_to_head\": [");
    for (int i = 0; i < 3; i++)
      printf("[%.7g, %.7g, %.7g, %.7g]%s", m.m[i][0], m.m[i][1], m.m[i][2], m.m[i][3], i < 2 ? ", " : "");
    printf("],\n");

    // Panel-space UV in, render-texture UV per channel out.
    printf("      \"distortion\": [\n");
    for (int j = 0; j < grid; j++)
      for (int i = 0; i < grid; i++) {
        float u = (float)i / (grid - 1), v = (float)j / (grid - 1);
        DistortionCoordinates_t d;
        bool ok = s->ComputeDistortion(eye, u, v, &d);
        printf("        {\"uv\": [%.5f, %.5f], \"ok\": %s, \"r\": [%.7g, %.7g], \"g\": [%.7g, %.7g], \"b\": [%.7g, %.7g]}%s\n",
               u, v, ok ? "true" : "false", d.rfRed[0], d.rfRed[1], d.rfGreen[0], d.rfGreen[1], d.rfBlue[0],
               d.rfBlue[1], (i == grid - 1 && j == grid - 1) ? "" : ",");
      }
    printf("      ]\n    }%s\n", ei == 0 ? "," : "");
  }
  printf("  }\n}\n");
  VR_Shutdown();
  return 0;
}
