# Enhanced Driver Monitoring System - Installation Guide

## Overview
This enhanced driver monitoring system adds multiple advanced features to your original code for more accurate driver drowsiness and distraction detection.

## New Features Added

### 1. **PERCLOS (Percentage of Eyelid Closure)**
- Industry-standard drowsiness metric
- Calculates percentage of time eyes are closed over 60-second window
- Two threshold levels: normal (15%) and critical (30%)

### 2. **Microsleep Detection**
- Detects brief sleep episodes (eyes closed >30 frames)
- Critical safety feature for preventing accidents
- Triggers immediate high-priority alerts

### 3. **Advanced Head Pose Estimation**
- 3D head tracking using solvePnP algorithm
- Monitors pitch, yaw, and roll angles
- Detects driver inattention when head turns away from road

### 4. **Enhanced Blink Detection**
- Distinguishes between normal blinks and drowsiness indicators
- Filters out false positives from eye movements
- Tracks blink patterns and frequency

### 5. **Multi-Level Alert System**
- Audio alerts with different tones for different conditions
- Threaded audio system prevents blocking
- Configurable alert cooldown periods

### 6. **Data Logging System**
- JSON-based logging of all monitoring metrics
- Session tracking with timestamps
- Useful for analysis and system improvement

### 7. **Performance Monitoring**
- Real-time FPS display
- System performance optimization
- Frame processing statistics

## Required Dependencies

Install the following packages:

```bash
# Core computer vision and ML libraries
pip install opencv-python
pip install mediapipe
pip install scipy
pip install numpy

# Audio system for alerts
pip install pygame

# Raspberry Pi camera (if not already installed)
pip install picamera2

# Additional utilities
pip install python-dateutil
```

## Hardware Requirements

- Raspberry Pi 3B+ or later
- PiCamera module or USB camera
- Speaker or headphones for audio alerts
- Minimum 2GB RAM recommended

## Configuration Options

The `Config` class contains all tunable parameters:

### Eye Tracking Thresholds
- `EAR_THRESH = 0.25` - Normal drowsiness threshold
- `EAR_CRITICAL = 0.20` - Severe drowsiness threshold
- `MICROSLEEP_FRAMES = 30` - Frames for microsleep detection

### Head Pose Thresholds (degrees)
- `HEAD_PITCH_THRESH = 20` - Up/down head movement
- `HEAD_YAW_THRESH = 25` - Left/right head movement  
- `HEAD_ROLL_THRESH = 15` - Head tilt angle

### PERCLOS Settings
- `PERCLOS_WINDOW = 60` - Analysis window in seconds
- `PERCLOS_THRESH = 0.15` - Warning threshold (15%)
- `PERCLOS_CRITICAL = 0.30` - Critical threshold (30%)

## Usage Instructions

1. **Basic Usage:**
   ```bash
   python enhanced-driver-monitor.py
   ```

2. **Controls:**
   - Press 'q' to quit
   - Press 's' to save current frame
   - System automatically logs data to `driver_monitoring.json`

3. **Alert Types:**
   - **Green "ALERT"** - Normal monitoring state
   - **Red "Drowsy"** - Eyes closed detection
   - **Red "SEVERE DROWSINESS"** - Critical EAR threshold
   - **Red "MICROSLEEP DETECTED!"** - Extended eye closure
   - **Red "HIGH PERCLOS"** - Elevated eye closure percentage
   - **Red "INATTENTION"** - Head pose indicates distraction
   - **Red "YAWNING"** - Mouth opening detected

## System Architecture

### Key Classes:
- `EyeTracker` - Advanced eye monitoring with PERCLOS
- `HeadPoseEstimator` - 3D head pose calculation
- `YawnDetector` - Enhanced mouth/yawn detection
- `AlertSystem` - Multi-modal notification system
- `DataLogger` - Session data recording
- `EnhancedDriverMonitor` - Main system coordinator

### Processing Pipeline:
1. Camera frame capture
2. MediaPipe face mesh detection
3. Feature extraction (eyes, head pose, mouth)
4. Multi-metric analysis
5. Alert condition evaluation
6. Visual display and audio alerts
7. Data logging

## Customization Options

### Adjusting Sensitivity:
- Modify threshold values in `Config` class
- Lower values = more sensitive detection
- Higher values = less false alarms

### Adding New Alert Types:
- Extend `AlertSystem.trigger_alert()` method
- Add SMS, email, or vehicle integration
- Implement custom notification sounds

### Performance Optimization:
- Adjust `FPS_TARGET` for your hardware
- Modify camera resolution in `CAMERA_WIDTH/HEIGHT`
- Reduce `PERCLOS_WINDOW` for faster response

## Troubleshooting

### Audio Issues:
- Ensure pygame is installed: `pip install pygame`
- Check system audio configuration
- Audio alerts will be disabled if pygame fails

### Camera Issues:
- Verify camera connection and enable in raspi-config
- Check camera permissions
- Try different camera indices if using USB camera

### Performance Issues:
- Reduce camera resolution
- Lower FPS target
- Disable data logging for better performance

### False Alarms:
- Increase threshold values in Config
- Adjust frame count requirements
- Calibrate for specific user/environment

## Data Analysis

The system logs data in JSON format with timestamps. Example analysis:

```python
import json
import pandas as pd

# Load logged data
with open('driver_monitoring.json', 'r') as f:
    data = [json.loads(line) for line in f]

# Convert to DataFrame for analysis
df = pd.DataFrame(data)

# Analyze PERCLOS trends
print(df['eye.perclos'].describe())

# Plot drowsiness over time
import matplotlib.pyplot as plt
plt.plot(df['timestamp'], df['eye.perclos'])
plt.title('PERCLOS Over Time')
plt.show()
```

## Safety Considerations

- This system is a monitoring aid, not a replacement for responsible driving
- Drivers should still take breaks when feeling tired
- System performance may vary with lighting conditions
- Regular calibration recommended for best results

## License and Disclaimer

This enhanced driver monitoring system is provided for educational and research purposes. Users assume all responsibility for proper implementation and use in real-world scenarios.