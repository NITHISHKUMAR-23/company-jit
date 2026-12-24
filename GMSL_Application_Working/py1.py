from picamera2 import Picamera2
import cv2
import mediapipe as mp
from scipy.spatial import distance as dist
import time

# ===== Thresholds =====
EAR_THRESH = 0.25
MAR_THRESH = 0.65

# ===== Mediapipe setup =====
mp_face_mesh = mp.solutions.face_mesh
face_mesh = mp_face_mesh.FaceMesh(static_image_mode=False, max_num_faces=1)
mp_draw = mp.solutions.drawing_utils

# ===== Helper functions =====
def eye_aspect_ratio(eye):
    A = dist.euclidean(eye[1], eye[5])
    B = dist.euclidean(eye[2], eye[4])
    C = dist.euclidean(eye[0], eye[3])
    return (A + B) / (2.0 * C)

def mouth_aspect_ratio(mouth):
    A = dist.euclidean(mouth[1], mouth[6])  # vertical approx
    B = dist.euclidean(mouth[2], mouth[5])
    C = dist.euclidean(mouth[0], mouth[3])  # horizontal
    return (A + B) / (2.0 * C)

# ===== Initialize Picamera2 =====
picam2 = Picamera2()
picam2.preview_configuration.main.size = (640, 480)
picam2.preview_configuration.main.format = "RGB888"
picam2.configure("preview")
picam2.start()
time.sleep(1)  # give camera time to warm up

print("Camera started. Press 'q' to quit.")

while True:
    frame = picam2.capture_array()
    frame_rgb = cv2.cvtColor(frame, cv2.COLOR_RGB2BGR)  # mediapipe uses RGB
    results = face_mesh.process(frame_rgb)

    status = []

    if results.multi_face_landmarks:
        for face_landmarks in results.multi_face_landmarks:
            landmarks = [(int(p.x * frame.shape[1]), int(p.y * frame.shape[0]))
                         for p in face_landmarks.landmark]

            # Eyes
            try:
                leftEye = [landmarks[i] for i in [33, 160, 158, 133, 153, 144]]
                rightEye = [landmarks[i] for i in [362, 385, 387, 263, 373, 380]]
                ear = (eye_aspect_ratio(leftEye) + eye_aspect_ratio(rightEye)) / 2.0
                if ear < EAR_THRESH:
                    status.append("Drowsy")

                # Mouth
                mouth = [landmarks[i] for i in [78, 81, 13, 311, 308, 402, 14, 87]]
                mar = mouth_aspect_ratio(mouth)
                if mar > MAR_THRESH:
                    status.append("Yawning")

                # Draw landmarks
                for (x, y) in landmarks:
                    cv2.circle(frame, (x, y), 1, (0, 255, 0), -1)

            except IndexError:
                pass  # skip if landmark indices not found

    text = " | ".join(status) if status else "OK"
    cv2.putText(frame, text, (30, 30),
                cv2.FONT_HERSHEY_SIMPLEX, 0.8, (0, 0, 255), 2)

    cv2.imshow("Driver Monitoring (Picamera2)", frame)
    if cv2.waitKey(1) & 0xFF == ord('q'):
        break

cv2.destroyAllWindows()
