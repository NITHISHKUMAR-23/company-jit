from picamera2 import Picamera2
import cv2
import mediapipe as mp
from scipy.spatial import distance as dist
import time
import numpy as np
import threading
import pygame  # For audio alerts
import json
import os
from datetime import datetime, timedelta
from collections import deque
import math

# ===== Enhanced Thresholds and Parameters =====
class Config:
    # Eye-related thresholds
    EAR_THRESH = 0.25
    EAR_CRITICAL = 0.20  # More severe drowsiness
    EYE_CLOSED_FRAMES = 16  # Frames to consider closed
    MICROSLEEP_FRAMES = 30  # Frames for microsleep detection
    
    # Mouth/Yawning thresholds
    MAR_THRESH = 0.65
    MAR_CRITICAL = 0.75  # Severe yawning
    YAWN_FRAMES = 15
    
    # Head pose thresholds (degrees)
    HEAD_PITCH_THRESH = 20  # Head down/up
    HEAD_YAW_THRESH = 25    # Head left/right
    HEAD_ROLL_THRESH = 15   # Head tilt
    INATTENTION_FRAMES = 30
    
    # PERCLOS calculation
    PERCLOS_WINDOW = 60     # Window in seconds
    PERCLOS_THRESH = 0.15   # 15% eye closure
    PERCLOS_CRITICAL = 0.30 # 30% eye closure
    
    # Blink detection
    BLINK_THRESH = 0.15
    MIN_BLINK_DURATION = 3  # frames
    MAX_BLINK_DURATION = 20 # frames
    
    # Alert system
    ALERT_COOLDOWN = 5      # seconds between alerts
    
    # Camera settings
    CAMERA_WIDTH = 640
    CAMERA_HEIGHT = 480
    FPS_TARGET = 30

# ===== Advanced Feature Classes =====

class EyeTracker:
    """Enhanced eye tracking with PERCLOS and microsleep detection"""
    def __init__(self):
        self.eye_closed_counter = 0
        self.blink_counter = 0
        self.microsleep_counter = 0
        self.ear_history = deque(maxlen=Config.PERCLOS_WINDOW * Config.FPS_TARGET)
        self.closed_eye_history = deque(maxlen=Config.PERCLOS_WINDOW * Config.FPS_TARGET)
        self.last_blink_time = 0
        self.in_blink = False
        self.blink_start_frame = 0
        
    def calculate_ear(self, eye_landmarks):
        """Calculate Eye Aspect Ratio"""
        A = dist.euclidean(eye_landmarks[1], eye_landmarks[5])
        B = dist.euclidean(eye_landmarks[2], eye_landmarks[4])
        C = dist.euclidean(eye_landmarks[0], eye_landmarks[3])
        return (A + B) / (2.0 * C)
    
    def detect_blink(self, ear):
        """Advanced blink detection"""
        current_time = time.time()
        
        if ear < Config.BLINK_THRESH:
            if not self.in_blink:
                self.in_blink = True
                self.blink_start_frame = 0
            self.blink_start_frame += 1
        else:
            if self.in_blink:
                blink_duration = self.blink_start_frame
                if Config.MIN_BLINK_DURATION <= blink_duration <= Config.MAX_BLINK_DURATION:
                    self.blink_counter += 1
                    self.last_blink_time = current_time
                self.in_blink = False
                
        return self.in_blink
    
    def calculate_perclos(self):
        """Calculate PERCLOS (Percentage of Eyelid Closure)"""
        if len(self.closed_eye_history) < Config.FPS_TARGET:  # Need at least 1 second of data
            return 0.0
        
        closed_frames = sum(self.closed_eye_history)
        total_frames = len(self.closed_eye_history)
        return closed_frames / total_frames
    
    def update(self, left_eye, right_eye):
        """Update eye tracking metrics"""
        left_ear = self.calculate_ear(left_eye)
        right_ear = self.calculate_ear(right_eye)
        ear = (left_ear + right_ear) / 2.0
        
        # Store EAR history
        self.ear_history.append(ear)
        
        # Detect eye closure
        is_closed = ear < Config.EAR_THRESH
        self.closed_eye_history.append(1 if is_closed else 0)
        
        # Detect blinks
        blink_detected = self.detect_blink(ear)
        
        # Count consecutive closed eyes
        if is_closed:
            self.eye_closed_counter += 1
        else:
            self.eye_closed_counter = 0
            
        # Detect microsleep (eyes closed for extended period)
        if self.eye_closed_counter > Config.MICROSLEEP_FRAMES:
            self.microsleep_counter += 1
        
        return {
            'ear': ear,
            'is_closed': is_closed,
            'eye_closed_frames': self.eye_closed_counter,
            'perclos': self.calculate_perclos(),
            'blink_detected': blink_detected,
            'microsleep': self.eye_closed_counter > Config.MICROSLEEP_FRAMES
        }

class HeadPoseEstimator:
    """Head pose estimation for distraction detection"""
    def __init__(self):
        self.inattention_counter = 0
        
        # 3D model points of face
        self.model_points = np.array([
            (0.0, 0.0, 0.0),             # Nose tip
            (0.0, -330.0, -65.0),        # Chin
            (-225.0, 170.0, -135.0),     # Left eye left corner
            (225.0, 170.0, -135.0),      # Right eye right corner
            (-150.0, -150.0, -125.0),    # Left mouth corner
            (150.0, -150.0, -125.0)      # Right mouth corner
        ])
        
    def get_head_pose(self, landmarks, image_size):
        """Calculate head pose angles"""
        # 2D image points
        image_points = np.array([
            landmarks[1],    # Nose tip
            landmarks[152],  # Chin
            landmarks[226],  # Left eye left corner
            landmarks[446],  # Right eye right corner
            landmarks[57],   # Left mouth corner
            landmarks[287]   # Right mouth corner
        ], dtype="double")
        
        # Camera internals
        focal_length = image_size[1]
        center = (image_size[1]/2, image_size[0]/2)
        camera_matrix = np.array([
            [focal_length, 0, center[0]],
            [0, focal_length, center[1]],
            [0, 0, 1]
        ], dtype="double")
        
        dist_coeffs = np.zeros((4,1))  # Assuming no lens distortion
        
        # Solve PnP
        success, rotation_vector, translation_vector = cv2.solvePnP(
            self.model_points, image_points, camera_matrix, dist_coeffs)
        
        if success:
            # Convert rotation vector to rotation matrix
            rotation_matrix, _ = cv2.Rodrigues(rotation_vector)
            
            # Calculate Euler angles
            sy = math.sqrt(rotation_matrix[0,0] * rotation_matrix[0,0] + 
                          rotation_matrix[1,0] * rotation_matrix[1,0])
            
            singular = sy < 1e-6
            
            if not singular:
                pitch = math.atan2(-rotation_matrix[2,1], rotation_matrix[2,2])
                yaw = math.atan2(-rotation_matrix[2,0], sy)
                roll = math.atan2(rotation_matrix[1,0], rotation_matrix[0,0])
            else:
                pitch = math.atan2(-rotation_matrix[2,1], rotation_matrix[2,2])
                yaw = math.atan2(-rotation_matrix[2,0], sy)
                roll = 0
                
            # Convert to degrees
            pitch = math.degrees(pitch)
            yaw = math.degrees(yaw)
            roll = math.degrees(roll)
            
            return pitch, yaw, roll
        
        return 0, 0, 0
    
    def update(self, landmarks, image_size):
        """Update head pose tracking"""
        pitch, yaw, roll = self.get_head_pose(landmarks, image_size)
        
        # Check for inattention (head turned away)
        inattention = (abs(pitch) > Config.HEAD_PITCH_THRESH or 
                      abs(yaw) > Config.HEAD_YAW_THRESH or
                      abs(roll) > Config.HEAD_ROLL_THRESH)
        
        if inattention:
            self.inattention_counter += 1
        else:
            self.inattention_counter = 0
        
        return {
            'pitch': pitch,
            'yaw': yaw, 
            'roll': roll,
            'inattention': self.inattention_counter > Config.INATTENTION_FRAMES,
            'inattention_frames': self.inattention_counter
        }

class YawnDetector:
    """Enhanced yawning detection"""
    def __init__(self):
        self.yawn_counter = 0
        self.consecutive_yawns = 0
        self.last_yawn_time = 0
        
    def calculate_mar(self, mouth_landmarks):
        """Calculate Mouth Aspect Ratio"""
        A = dist.euclidean(mouth_landmarks[1], mouth_landmarks[6])
        B = dist.euclidean(mouth_landmarks[2], mouth_landmarks[5]) 
        C = dist.euclidean(mouth_landmarks[0], mouth_landmarks[3])
        return (A + B) / (2.0 * C)
    
    def update(self, mouth_landmarks):
        """Update yawn detection"""
        mar = self.calculate_mar(mouth_landmarks)
        current_time = time.time()
        
        is_yawning = mar > Config.MAR_THRESH
        is_severe_yawn = mar > Config.MAR_CRITICAL
        
        if is_yawning:
            self.yawn_counter += 1
        else:
            if self.yawn_counter > Config.YAWN_FRAMES:
                self.consecutive_yawns += 1
                self.last_yawn_time = current_time
            self.yawn_counter = 0
        
        return {
            'mar': mar,
            'is_yawning': is_yawning,
            'is_severe_yawn': is_severe_yawn,
            'yawn_frames': self.yawn_counter,
            'consecutive_yawns': self.consecutive_yawns
        }

class AlertSystem:
    """Multi-modal alert system"""
    def __init__(self):
        self.last_alert_time = 0
        self.alert_active = False
        
        # Initialize pygame for audio
        try:
            pygame.mixer.init()
            self.audio_available = True
        except:
            self.audio_available = False
            print("Audio system not available")
    
    def play_alert_sound(self, alert_type="drowsy"):
        """Play audio alert"""
        if not self.audio_available:
            return
            
        try:
            # Generate different tones for different alerts
            if alert_type == "drowsy":
                self.play_tone(800, 0.5)  # 800Hz for 0.5 seconds
            elif alert_type == "microsleep":
                for _ in range(3):  # Triple beep
                    self.play_tone(1000, 0.2)
                    time.sleep(0.1)
            elif alert_type == "inattention":
                self.play_tone(600, 0.3)
        except Exception as e:
            print(f"Audio alert error: {e}")
    
    def play_tone(self, frequency, duration):
        """Generate and play a tone"""
        sample_rate = 22050
        frames = int(duration * sample_rate)
        arr = np.zeros(frames)
        
        for i in range(frames):
            arr[i] = np.sin(2 * np.pi * frequency * i / sample_rate)
        
        arr = (arr * 32767).astype(np.int16)
        sound = pygame.sndarray.make_sound(arr)
        sound.play()
    
    def should_alert(self):
        """Check if enough time has passed for next alert"""
        current_time = time.time()
        return (current_time - self.last_alert_time) > Config.ALERT_COOLDOWN
    
    def trigger_alert(self, alert_type, message):
        """Trigger appropriate alert"""
        if not self.should_alert():
            return False
            
        self.last_alert_time = time.time()
        self.alert_active = True
        
        print(f"ALERT: {message}")
        
        # Audio alert in separate thread
        if self.audio_available:
            alert_thread = threading.Thread(target=self.play_alert_sound, args=(alert_type,))
            alert_thread.daemon = True
            alert_thread.start()
        
        # Could add more alert types here:
        # - Send SMS/Email
        # - Log to file
        # - Trigger vehicle systems
        
        return True

class DataLogger:
    """Log driver monitoring data for analysis"""
    def __init__(self, log_file="driver_monitoring.json"):
        self.log_file = log_file
        self.session_start = datetime.now()
        
    def log_data(self, data):
        """Log monitoring data"""
        timestamp = datetime.now().isoformat()
        log_entry = {
            'timestamp': timestamp,
            'session_duration': str(datetime.now() - self.session_start),
            **data
        }
        
        # Append to log file
        try:
            with open(self.log_file, 'a') as f:
                f.write(json.dumps(log_entry) + '\n')
        except Exception as e:
            print(f"Logging error: {e}")

# ===== Main Enhanced Driver Monitoring System =====

class EnhancedDriverMonitor:
    def __init__(self):
        # Initialize MediaPipe
        self.mp_face_mesh = mp.solutions.face_mesh
        self.face_mesh = self.mp_face_mesh.FaceMesh(
            static_image_mode=False, 
            max_num_faces=1,
            refine_landmarks=True,
            min_detection_confidence=0.7,
            min_tracking_confidence=0.5
        )
        self.mp_draw = mp.solutions.drawing_utils
        
        # Initialize feature detectors
        self.eye_tracker = EyeTracker()
        self.head_pose_estimator = HeadPoseEstimator()
        self.yawn_detector = YawnDetector()
        self.alert_system = AlertSystem()
        self.data_logger = DataLogger()
        
        # Performance monitoring
        self.fps = 0
        self.frame_count = 0
        self.start_time = time.time()
        
    def process_frame(self, frame):
        """Process single frame for driver monitoring"""
        frame_rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        results = self.face_mesh.process(frame_rgb)
        
        status = []
        monitoring_data = {}
        
        if results.multi_face_landmarks:
            for face_landmarks in results.multi_face_landmarks:
                landmarks = [(int(p.x * frame.shape[1]), int(p.y * frame.shape[0]))
                           for p in face_landmarks.landmark]
                
                try:
                    # Enhanced eye tracking
                    left_eye = [landmarks[i] for i in [33, 160, 158, 133, 153, 144]]
                    right_eye = [landmarks[i] for i in [362, 385, 387, 263, 373, 380]]
                    eye_data = self.eye_tracker.update(left_eye, right_eye)
                    
                    # Head pose estimation
                    head_pose_data = self.head_pose_estimator.update(landmarks, frame.shape)
                    
                    # Yawn detection
                    mouth = [landmarks[i] for i in [78, 81, 13, 311, 308, 402, 14, 87]]
                    yawn_data = self.yawn_detector.update(mouth)
                    
                    # Combine monitoring data
                    monitoring_data = {
                        'eye': eye_data,
                        'head_pose': head_pose_data,
                        'yawn': yawn_data,
                        'fps': self.fps
                    }
                    
                    # Determine alerts
                    self.check_and_trigger_alerts(monitoring_data, status)
                    
                    # Draw enhanced visualizations
                    self.draw_monitoring_info(frame, landmarks, monitoring_data)
                    
                except (IndexError, Exception) as e:
                    print(f"Processing error: {e}")
                    pass
        else:
            status.append("No Face Detected")
        
        # Update FPS
        self.frame_count += 1
        elapsed = time.time() - self.start_time
        if elapsed > 1.0:
            self.fps = self.frame_count / elapsed
            self.frame_count = 0
            self.start_time = time.time()
        
        # Log data periodically
        if self.frame_count % 30 == 0:  # Log every 30 frames
            self.data_logger.log_data(monitoring_data)
        
        return status
    
    def check_and_trigger_alerts(self, data, status):
        """Check conditions and trigger appropriate alerts"""
        eye_data = data.get('eye', {})
        head_data = data.get('head_pose', {})
        yawn_data = data.get('yawn', {})
        
        # Critical drowsiness (microsleep)
        if eye_data.get('microsleep', False):
            status.append("MICROSLEEP DETECTED!")
            self.alert_system.trigger_alert("microsleep", "CRITICAL: Microsleep episode detected!")
        
        # Severe drowsiness
        elif eye_data.get('ear', 1.0) < Config.EAR_CRITICAL:
            status.append("SEVERE DROWSINESS")
            self.alert_system.trigger_alert("drowsy", "Severe drowsiness detected!")
        
        # Regular drowsiness
        elif eye_data.get('eye_closed_frames', 0) > Config.EYE_CLOSED_FRAMES:
            status.append("Drowsy")
        
        # High PERCLOS
        perclos = eye_data.get('perclos', 0)
        if perclos > Config.PERCLOS_CRITICAL:
            status.append("HIGH PERCLOS")
            self.alert_system.trigger_alert("drowsy", f"High PERCLOS: {perclos:.2%}")
        elif perclos > Config.PERCLOS_THRESH:
            status.append("Elevated PERCLOS")
        
        # Inattention
        if head_data.get('inattention', False):
            status.append("INATTENTION")
            self.alert_system.trigger_alert("inattention", "Driver inattention detected!")
        
        # Yawning
        if yawn_data.get('is_severe_yawn', False):
            status.append("SEVERE YAWNING")
        elif yawn_data.get('is_yawning', False):
            status.append("Yawning")
        
        # No alerts
        if not status:
            status.append("ALERT")
    
    def draw_monitoring_info(self, frame, landmarks, data):
        """Draw enhanced monitoring information on frame"""
        # Draw key facial landmarks
        key_landmarks = [33, 133, 362, 263, 1, 152, 78, 308]  # Eyes, nose, chin, mouth corners
        for idx in key_landmarks:
            if idx < len(landmarks):
                cv2.circle(frame, landmarks[idx], 2, (0, 255, 0), -1)
        
        # Draw info panel
        y_offset = 30
        line_height = 25
        
        # Eye metrics
        eye_data = data.get('eye', {})
        cv2.putText(frame, f"EAR: {eye_data.get('ear', 0):.3f}", 
                   (10, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2)
        y_offset += line_height
        
        cv2.putText(frame, f"PERCLOS: {eye_data.get('perclos', 0):.2%}", 
                   (10, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2)
        y_offset += line_height
        
        cv2.putText(frame, f"Closed Frames: {eye_data.get('eye_closed_frames', 0)}", 
                   (10, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2)
        y_offset += line_height
        
        # Head pose metrics
        head_data = data.get('head_pose', {})
        cv2.putText(frame, f"Head: P:{head_data.get('pitch', 0):.1f} Y:{head_data.get('yaw', 0):.1f} R:{head_data.get('roll', 0):.1f}", 
                   (10, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 2)
        y_offset += line_height
        
        # Yawn metrics
        yawn_data = data.get('yawn', {})
        cv2.putText(frame, f"MAR: {yawn_data.get('mar', 0):.3f}", 
                   (10, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 2)
        y_offset += line_height
        
        # Performance metrics
        cv2.putText(frame, f"FPS: {data.get('fps', 0):.1f}", 
                   (10, y_offset), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)

# ===== Main Execution Loop =====
def main():
    # Initialize enhanced driver monitor
    monitor = EnhancedDriverMonitor()
    
    # Initialize Picamera2
    picam2 = Picamera2()
    picam2.preview_configuration.main.size = (Config.CAMERA_WIDTH, Config.CAMERA_HEIGHT)
    picam2.preview_configuration.main.format = "RGB888"
    picam2.configure("preview")
    picam2.start()
    time.sleep(2)  # Camera warm-up
    
    print("Enhanced Driver Monitoring System Started")
    print("Features: PERCLOS, Microsleep, Head Pose, Advanced Alerts")
    print("Press 'q' to quit, 's' to save current frame")
    
    try:
        while True:
            # Capture frame
            frame = picam2.capture_array()
            
            # Process frame
            status = monitor.process_frame(frame)
            
            # Display status
            status_text = " | ".join(status) if status else "MONITORING"
            color = (0, 255, 0) if status_text == "ALERT" else (0, 0, 255)
            
            cv2.putText(frame, status_text, (30, Config.CAMERA_HEIGHT - 30),
                       cv2.FONT_HERSHEY_SIMPLEX, 0.8, color, 2)
            
            # Show frame
            cv2.imshow("Enhanced Driver Monitor", frame)
            
            # Handle key presses
            key = cv2.waitKey(1) & 0xFF
            if key == ord('q'):
                break
            elif key == ord('s'):
                timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
                cv2.imwrite(f"driver_monitor_{timestamp}.jpg", frame)
                print(f"Frame saved: driver_monitor_{timestamp}.jpg")
                
    except KeyboardInterrupt:
        print("\nShutting down...")
    finally:
        cv2.destroyAllWindows()
        picam2.stop()

if __name__ == "__main__":
    main()
