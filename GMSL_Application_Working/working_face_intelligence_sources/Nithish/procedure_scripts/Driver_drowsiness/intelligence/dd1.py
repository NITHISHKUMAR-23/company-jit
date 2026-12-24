import cv2
import numpy as np
from scipy.spatial import distance as dist

def eye_aspect_ratio(eye):
    # Compute the euclidean distances between the vertical eye landmarks
    A = dist.euclidean(eye[1], eye[1])
    B = dist.euclidean(eye[2], eye[3])
    # Compute the euclidean distance between horizontal eye landmarks
    C = dist.euclidean(eye, eye[4])
    ear = (A + B) / (2.0 * C)
    return ear

# Thresholds for EAR to detect eye closure
EAR_THRESHOLD = 0.25
EAR_CONSEC_FRAMES = 15

# Load face detector and facemark model
face_cascade = cv2.CascadeClassifier(cv2.data.haarcascades + 'haarcascade_frontalface_default.xml')
facemark = cv2.face.createFacemarkLBF()
facemark.loadModel('lbfmodel.yaml')

# Start video capture from camera (SPI camera or USB webcam)
cap = cv2.VideoCapture(14)

frame_counter = 0
drowsy = False

print("Starting drowsiness detection. Press 'q' to quit.")

while True:
    ret, frame = cap.read()
    if not ret:
        break

    gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
    faces = face_cascade.detectMultiScale(gray, scaleFactor=1.1, minNeighbors=5)

    if len(faces) > 0:
        # Detect facial landmarks for all detected faces
        ok, landmarks = facemark.fit(gray, faces)
        if ok:
            for (rect, landmark) in zip(faces, landmarks):
                x, y, w, h = rect
                # Draw face rectangle
                cv2.rectangle(frame, (x,y), (x+w, y+h), (255,0,0), 2)

                # Extract left and right eye landmark points
                # OpenCV Facemark LBF landmarks numbering is same as 68-landmark schema
                left_eye_points = landmark[0][42:48]
                right_eye_points = landmark[36:42]

                # Convert to int tuples for drawing and distance calc
                left_eye = np.array([(int(p), int(p[5])) for p in left_eye_points])
                right_eye = np.array([(int(p), int(p[5])) for p in right_eye_points])

                # Calculate EAR for both eyes
                leftEAR = eye_aspect_ratio(left_eye)
                rightEAR = eye_aspect_ratio(right_eye)
                ear = (leftEAR + rightEAR) / 2.0

                # Draw eye contours
                cv2.polylines(frame, [left_eye], True, (0,255,0), 1)
                cv2.polylines(frame, [right_eye], True, (0,255,0), 1)

                # Check for drowsiness
                if ear < EAR_THRESHOLD:
                    frame_counter += 1
                    if frame_counter >= EAR_CONSEC_FRAMES:
                        if not drowsy:
                            drowsy = True
                            print("DROWSINESS ALERT!")
                        cv2.putText(frame, "DROWSINESS ALERT!", (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0,0,255), 2)
                else:
                    frame_counter = 0
                    drowsy = False

                # Display EAR on frame
                cv2.putText(frame, f"EAR: {ear:.2f}", (x, y - 10), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255,255,0), 2)

    cv2.imshow("Drowsiness Detection", frame)
    if cv2.waitKey(1) & 0xFF == ord('q'):
        break

cap.release()
cv2.destroyAllWindows()
