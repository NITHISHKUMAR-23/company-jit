# gcc -o run_Arducam_Demo obj/ArducamDemo.o obj/ArduCAM.o obj/bcm283x_board_driver.o obj/sccb_bus.o -Wall -pthread -ljpeg
# sudo ./run_Arducam_Demo | python3 intelligence.py

import sys
import cv2
import numpy as np
from scipy.spatial import distance as dist

# ===== Thresholds =====
EAR_THRESH = 0.25   # Drowsiness
MAR_THRESH = 0.65   # Yawning

# ===== Face + Landmarks =====
face_cascade = cv2.CascadeClassifier(cv2.data.haarcascades + "haarcascade_frontalface_default.xml")
facemark = cv2.face.createFacemarkLBF()
facemark.loadModel("lbfmodel.yaml")   # put in same folder

# ===== EAR + MAR helpers =====
def eye_aspect_ratio(eye):
    A = dist.euclidean(eye[1], eye[5])
    B = dist.euclidean(eye[2], eye[4])
    C = dist.euclidean(eye[0], eye[3])
    return (A + B) / (2.0 * C)

def mouth_aspect_ratio(mouth):
    A = dist.euclidean(mouth[3], mouth[9])
    B = dist.euclidean(mouth[2], mouth[10])
    C = dist.euclidean(mouth[4], mouth[8])
    D = dist.euclidean(mouth[0], mouth[6])
    return (A + B + C) / (3.0 * D)

# ===== MJPEG Stream Reader =====
data = b""
while True:
    chunk = sys.stdin.buffer.read(4096)
    if not chunk:
        break
    data += chunk
    a = data.find(b'\xff\xd8')  # JPEG start
    b = data.find(b'\xff\xd9')  # JPEG end
    if a != -1 and b != -1:
        jpg = data[a:b+2]
        data = data[b+2:]
        frame = cv2.imdecode(np.frombuffer(jpg, dtype=np.uint8), cv2.IMREAD_COLOR)
        if frame is None:
            continue

        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        faces = face_cascade.detectMultiScale(gray, 1.3, 5)

        for (x, y, w, h) in faces:
            _, landmarks = facemark.fit(gray, [(x, y, w, h)])
            if landmarks:
                shape = landmarks[0][0]

                # EAR (eyes)
                leftEye = shape[36:42]
                rightEye = shape[42:48]
                ear = (eye_aspect_ratio(leftEye) + eye_aspect_ratio(rightEye)) / 2.0

                # MAR (mouth)
                mouth = shape[48:68]
                mar = mouth_aspect_ratio(mouth)

                # Status
                status = []
                if ear < EAR_THRESH:
                    status.append("Drowsy")
                if mar > MAR_THRESH:
                    status.append("Yawning")

                # Head pose (simple check: face rectangle aspect)
                if w > h * 1.5:
                    status.append("Looks Away")
                elif h > w * 1.5:
                    status.append("Head Down")

                # Overlay results
                text = " | ".join(status) if status else "OK"
                cv2.putText(frame, text, (x, y-10),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0,0,255), 2)

                # Draw landmarks
                for (x1,y1) in shape:
                    cv2.circle(frame, (int(x1),int(y1)), 1, (0,255,0), -1)

        cv2.imshow("Driver Monitoring", frame)
        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

cv2.destroyAllWindows()
