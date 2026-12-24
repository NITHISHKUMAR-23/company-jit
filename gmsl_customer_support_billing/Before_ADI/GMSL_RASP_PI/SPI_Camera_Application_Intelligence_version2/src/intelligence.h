#ifndef INTELLIGENCE_H
#define INTELLIGENCE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int drowsy;        // 0/1
    int yawning;       // 0/1
    int looking_away;  // 0/1
    int head_down;     // 0/1
    int phone_use;     // 0/1 (heuristic)
    float eye_ratio;   // heuristic ratio
    float mouth_ratio; // heuristic ratio
} IntelResult;

/**
 * Initialize intelligence module.
 * cascade_dir: path where Haar cascade xml files are located (e.g. "/usr/share/opencv4/haarcascades/")
 * Returns 0 on success, non-zero on error.
 */
int initialize_intelligence(const char *cascade_dir);

/**
 * Shutdown intelligence module and free resources.
 */
void shutdown_intelligence();

/**
 * Analyze one RGB24 frame (packed RGB, row-major).
 * rgb24: pointer to width*height*3 bytes (R,G,B)
 * w,h: frame size
 * out: pointer to IntelResult filled by function
 * returns 0 on success, non-zero on error
 */
int analyze_frame_rgb24(const unsigned char *rgb24, int w, int h, IntelResult *out);

#ifdef __cplusplus
}
#endif

#endif // INTELLIGENCE_H
