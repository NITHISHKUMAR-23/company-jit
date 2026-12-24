#ifndef INTELLIGENCE_H
#define INTELLIGENCE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int drowsy;        // 1 if drowsiness detected
    int yawning;       // 1 if yawning detected
    int looking_away;  // 1 if looking away detected
    int head_down;     // 1 if head down detected
    int phone_use;     // 1 if phone use detected (heuristic)
    float eye_ratio;   // average eye height/width ratio
    float mouth_ratio; // mouth height/width ratio
} IntelResult;

/**
 * Initialize intelligence module with cascade path.
 * Example path: "/usr/share/opencv4/haarcascades/"
 */
int initialize_intelligence(const char *cascade_dir);

/**
 * Shutdown intelligence module.
 */
void shutdown_intelligence();

/**
 * Analyze one RGB24 frame (R,G,B order).
 */
int analyze_frame_rgb24(const unsigned char *rgb24, int w, int h, IntelResult *out);

#ifdef __cplusplus
}
#endif

#endif // INTELLIGENCE_H
