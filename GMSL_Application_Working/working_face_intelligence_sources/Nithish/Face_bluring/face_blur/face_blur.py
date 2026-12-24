import cv2
 
# Load the cascade

face_cascade = cv2.CascadeClassifier('haarcascade_frontalface_default.xml')
 
# Open video file

cap = cv2.VideoCapture('input.mp4')
 
# Get video properties

fourcc = cv2.VideoWriter_fourcc(*'mp4v')

fps = cap.get(cv2.CAP_PROP_FPS)

width  = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))

height = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
 
out = cv2.VideoWriter('output.mp4', fourcc, fps, (width, height))
 
while cap.isOpened():

    ret, frame = cap.read()

    if not ret:

        break
 
    gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)

    faces = face_cascade.detectMultiScale(gray, scaleFactor=1.1, minNeighbors=4)
 
    for (x, y, w, h) in faces:

        face_roi = frame[y:y+h, x:x+w]

        face_roi = cv2.GaussianBlur(face_roi, (99, 99), 30)

        frame[y:y+h, x:x+w] = face_roi
 
    out.write(frame)

    cv2.imshow('Processed Video', frame)

    if cv2.waitKey(1) & 0xFF == ord('q'):

        break
 
cap.release()

out.release()

cv2.destroyAllWindows()
