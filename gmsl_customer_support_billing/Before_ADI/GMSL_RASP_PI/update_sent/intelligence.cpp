#include "intelligence.h"
#include <opencv2/opencv.hpp>
#include <opencv2/dnn.hpp>
#include <iostream>

using namespace cv;
using namespace dnn;
using namespace std;

static Net net;
static bool initialized = false;

extern "C" void intelligenceSupport(unsigned char *frameData, int frameLength) {
    if (!initialized) {
        // Load YOLOv8n ONNX model (download separately from Ultralytics)
        net = readNetFromONNX("yolov8n.onnx");
        net.setPreferableBackend(DNN_BACKEND_OPENCV);
        net.setPreferableTarget(DNN_TARGET_CPU);
        initialized = true;
        cout << "[INTELLIGENCE] Model loaded." << endl;
    }

    // Convert JPEG buffer -> cv::Mat
    Mat jpegData(1, frameLength, CV_8UC1, frameData);
    Mat frame = imdecode(jpegData, IMREAD_COLOR);
    if (frame.empty()) return;

    // Preprocess
    Mat blob = blobFromImage(frame, 1/255.0, Size(640,640), Scalar(), true, false);
    net.setInput(blob);
    Mat detections = net.forward();

    Scalar humanColor(0,0,255), animalColor(0,255,0), vehicleColor(255,0,0);
    int humans=0, animals=0, vehicles=0;

    const float* data = (float*)detections.data;
    for (int i = 0; i < detections.rows; i++, data += detections.cols) {
        float confidence = data[4];
        if (confidence > 0.5) {
            int classId = max_element(data+5, data+detections.cols) - (data+5);
            float score = data[5+classId];
            if (score < 0.5) continue;

            int x = (int)(data[0] * frame.cols);
            int y = (int)(data[1] * frame.rows);
            int w = (int)(data[2] * frame.cols);
            int h = (int)(data[3] * frame.rows);
            Rect box(x-w/2, y-h/2, w, h);

            string label;
            if (classId == 0) { // person
                rectangle(frame, box, humanColor, 2);
                label = "Human";
                humans++;
            } else if (classId == 16 || classId == 17) { // dog/cat
                rectangle(frame, box, animalColor, 2);
                label = "Animal";
                animals++;
            } else if (classId >= 2 && classId <= 8) { // car,bus,truck,bike
                rectangle(frame, box, vehicleColor, 2);
                label = "Vehicle";
                vehicles++;
            }

            if (!label.empty()) {
                putText(frame, label, Point(box.x, box.y-5), FONT_HERSHEY_SIMPLEX, 0.5, Scalar(255,255,255), 2);
            }
        }
    }

    // Draw left panel
    int panelWidth = 200;
    rectangle(frame, Rect(0,0,panelWidth,frame.rows), Scalar(50,50,50), FILLED);
    putText(frame, "Detections:", Point(10,30), FONT_HERSHEY_SIMPLEX, 0.7, Scalar(255,255,255), 2);
    putText(frame, "Humans: " + to_string(humans), Point(10,70), FONT_HERSHEY_SIMPLEX, 0.6, Scalar(0,0,255), 2);
    putText(frame, "Animals: " + to_string(animals), Point(10,110), FONT_HERSHEY_SIMPLEX, 0.6, Scalar(0,255,0), 2);
    putText(frame, "Vehicles: " + to_string(vehicles), Point(10,150), FONT_HERSHEY_SIMPLEX, 0.6, Scalar(255,0,0), 2);

    // Show window
    imshow("Intelligent Stream", frame);
    waitKey(1);
}
