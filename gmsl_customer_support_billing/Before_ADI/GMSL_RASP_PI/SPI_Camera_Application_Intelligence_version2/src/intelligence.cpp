// intelligence.cpp
#include "intelligence.h"
#include <opencv2/opencv.hpp>
#include <vector>
#include <string>
#include <mutex>

using namespace cv;
using namespace std;

static CascadeClassifier face_cascade;
static CascadeClassifier eye_cascade;
static CascadeClassifier mouth_cascade;
static bool initialized = false;
static std::mutex intel_mutex;

// Simple temporal filters (frame counters)
static int consecutive_eye_closed = 0;
static int consecutive_yawn = 0;
static const int EYE_CLOSED_FRAMES_THRESHOLD = 8;   // tune
static const int YAWN_FRAMES_THRESHOLD = 3;        // tune

int initialize_intelligence(const char *cascade_dir) {
    lock_guard<mutex> lock(intel_mutex);
    if (initialized) return 0;
    string dir = cascade_dir ? cascade_dir : "";
    string face_path = dir + "haarcascade_frontalface_default.xml";
    string eye_path  = dir + "haarcascade_eye.xml";
    string mouth_path = dir + "haarcascade_mcs_mouth.xml";
    // Try a few common names if mouth cascade not found
    if (!face_cascade.load(face_path) ) {
        // try without dir
        if (!face_cascade.load("haarcascade_frontalface_default.xml")) return -1;
    }
    if (!eye_cascade.load(eye_path)) {
        if (!eye_cascade.load("haarcascade_eye.xml")) {
            // eyes may be missing -> still continue but detection will be less accurate
        }
    }
    if (!mouth_cascade.load(mouth_path)) {
        // fallback - try alternate names
        mouth_cascade.load("haarcascade_mcs_mouth.xml");
        // if still fails, mouth detection will be disabled
    }
    initialized = true;
    consecutive_eye_closed = 0;
    consecutive_yawn = 0;
    return 0;
}

void shutdown_intelligence() {
    lock_guard<mutex> lock(intel_mutex);
    face_cascade = CascadeClassifier();
    eye_cascade = CascadeClassifier();
    mouth_cascade = CascadeClassifier();
    initialized = false;
}

static Mat rgb24_to_mat(const unsigned char *rgb24, int w, int h) {
    Mat img(h, w, CV_8UC3);
    // rgb24 is R G B
    memcpy(img.data, rgb24, w * h * 3);
    // convert to BGR because OpenCV uses BGR
    cvtColor(img, img, COLOR_RGB2BGR);
    return img;
}

int analyze_frame_rgb24(const unsigned char *rgb24, int w, int h, IntelResult *out) {
    if (!initialized) return -1;
    if (!rgb24 || !out || w <= 0 || h <= 0) return -2;

    lock_guard<mutex> lock(intel_mutex);
    Mat img = rgb24_to_mat(rgb24, w, h);
    Mat gray;
    cvtColor(img, gray, COLOR_BGR2GRAY);
    equalizeHist(gray, gray);

    vector<Rect> faces;
    face_cascade.detectMultiScale(gray, faces, 1.1, 3, 0, Size(80,80));

    // Reset output
    out->drowsy = 0;
    out->yawning = 0;
    out->looking_away = 0;
    out->head_down = 0;
    out->phone_use = 0;
    out->eye_ratio = 1.0f;
    out->mouth_ratio = 0.0f;

    if (faces.empty()) {
        // No face detected -> heuristics: cannot say much
        return 0;
    }

    // pick largest face
    Rect face = faces[0];
    for (auto &f : faces) if (f.area() > face.area()) face = f;

    // approximate face center relative to frame
    Point face_center(face.x + face.width/2, face.y + face.height/2);
    float cx = (float)face_center.x / w;
    float cy = (float)face_center.y / h;

    // head pose heuristics
    // looking_away: face center is far from frame center horizontally
    float dx = (cx - 0.5f);
    if (fabs(dx) > 0.18f) out->looking_away = 1; // tune threshold
    // head_down: face center is lower than a vertical threshold
    if (cy > 0.62f) out->head_down = 1;

    // detect eyes inside face ROI
    Mat faceROI = gray(face);
    vector<Rect> eyes;
    if (!eye_cascade.empty()) {
        eye_cascade.detectMultiScale(faceROI, eyes, 1.1, 3, 0, Size(10,10));
    }

    // compute a simple eye aspect ratio approximation: average eye height/width
    float avg_eye_ratio = 1.0f;
    if (!eyes.empty()) {
        float sum_ratio = 0.0f;
        for (auto &e : eyes) {
            float ratio = (float)e.height / (float)e.width;
            sum_ratio += ratio;
        }
        avg_eye_ratio = sum_ratio / eyes.size();
        out->eye_ratio = avg_eye_ratio;
        // eyes closed -> bounding box becomes short in height -> ratio small
        if (avg_eye_ratio < 0.18f) { // tune threshold
            consecutive_eye_closed++;
        } else {
            consecutive_eye_closed = 0;
        }
        if (consecutive_eye_closed >= EYE_CLOSED_FRAMES_THRESHOLD) out->drowsy = 1;
    } else {
        // no eyes detected -> if face present but no eyes, maybe eyes closed or occluded
        consecutive_eye_closed++;
        if (consecutive_eye_closed >= EYE_CLOSED_FRAMES_THRESHOLD) out->drowsy = 1;
    }

    // mouth detection (heuristic yawning)
    vector<Rect> mouths;
    if (!mouth_cascade.empty()) {
        // restrict mouth search to lower half of face
        Rect lower_half(face.x, face.y + face.height/2, face.width, face.height/2);
        Mat lowerROI = gray(lower_half);
        mouth_cascade.detectMultiScale(lowerROI, mouths, 1.1, 3, 0, Size(20,10));
        if (!mouths.empty()) {
            // pick largest mouth
            Rect mouth = mouths[0];
            for (auto &m : mouths) if (m.area() > mouth.area()) mouth = m;
            float mouth_h = (float)mouth.height;
            float mouth_w = (float)mouth.width;
            float mouth_ratio = mouth_h / mouth_w;
            out->mouth_ratio = mouth_ratio;
            if (mouth_ratio > 0.35f) {
                consecutive_yawn++;
            } else {
                consecutive_yawn = 0;
            }
            if (consecutive_yawn >= YAWN_FRAMES_THRESHOLD) out->yawning = 1;
        } else {
            consecutive_yawn = 0;
        }
    }

    // phone use heuristic: if face looks away and there is a skin-colored patch near right/left edge of face,
    // or the face bounding box is small and near one side (holding phone near face). This is a heuristic and will
    // produce false positives.
    if (out->looking_away) {
        // search a small region next to face for a skin-colored blob
        int margin = face.width/2;
        int rx = max(0, face.x - margin);
        int ry = max(0, face.y);
        int rw = min(w - rx, face.width + 2*margin);
        int rh = min(h - ry, face.height + margin);
        Rect probe(rx, ry, rw, rh);
        Mat probeBGR = img(probe);
        Mat hsv;
        cvtColor(probeBGR, hsv, COLOR_BGR2HSV);
        Mat skinMask;
        inRange(hsv, Scalar(0, 30, 60), Scalar(25, 255, 255), skinMask); // very rough
        double skinPercent = 100.0 * countNonZero(skinMask) / (probe.width * probe.height);
        if (skinPercent > 8.0) {
            out->phone_use = 1;
        }
    }

    return 0;
}
