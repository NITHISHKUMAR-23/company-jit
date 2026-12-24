import cv2

for i in range(30):  # check /dev/video0 to /dev/video29
    cap = cv2.VideoCapture(i)
    if cap.isOpened():
        ret, frame = cap.read()
        if ret:
            print(f"Camera found on /dev/video{i}")
        cap.release()
