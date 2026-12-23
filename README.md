# PharmaChain Edge

An intelligent IoT-based pharmaceutical cold-chain monitoring system
designed for B2B medicine transportation.

## Project Overview

Pharmaceutical shipments are vulnerable to temperature excursions,
improper handling, prolonged door openings and environmental changes.

PharmaChain Edge proposes a smart transport box that monitors shipment
conditions, processes sensor data locally, detects anomalies and
transmits risk assessments to a cloud dashboard.

## Objectives

- Monitor temperature, humidity, motion and door status.
- Perform real-time data processing using an ESP32.
- Detect context-aware anomalies using lightweight edge intelligence.
- Classify shipment conditions as NORMAL, WARNING or CRITICAL.
- Transmit periodic summaries and immediate critical alerts.
- Preserve data during network outages using microSD storage.
- Provide cloud-based shipment monitoring and historical analytics.

## System Architecture

```text
           Multi-Sensor Data
                   |
    Temperature + Humidity + Motion + Door
                   |
           ESP32 Edge Controller
                   |
            Data Processing
                   |
        Trend & Duration Analysis
                   |
           Anomaly Detection
                   |
            Risk Assessment
                   |
        NORMAL / WARNING / CRITICAL
                   |
           Local microSD Buffer
                   |
             4G LTE Module
                   |
              Cloud Server
                   |
        Dashboard & Alert System
```

## Key Features

- Multi-sensor environmental monitoring
- Context-aware anomaly detection
- Lightweight edge intelligence
- 20-second summary transmission
- Immediate critical-event transmission
- Offline store-and-forward mechanism
- Cloud storage and visualization
- Shipment risk assessment

## Hardware Components

| Component | Purpose |
|---|---|
| ESP32 DevKit | Edge processing and control |
| DS18B20 | Temperature monitoring |
| SHT31 | Humidity and temperature monitoring |
| MPU6050 | Motion, vibration and shock detection |
| Magnetic Reed Switch | Door opening and closing detection |
| SIM7600 4G Module | Cellular internet connectivity |
| MicroSD Card Module | Offline data buffering |
| Battery / Power Supply | Portable operation |
| Insulated Transport Box | Physical prototype enclosure |

## Software Stack

- Embedded programming: C/C++ (Arduino framework)
- Edge intelligence: Lightweight statistical models / TinyML
- Communication: 4G LTE, MQTT or HTTPS
- Local storage: MicroSD
- Model training: Python
- Cloud storage: To be finalized
- Dashboard: To be finalized

## Working Principle

1. Sensors continuously collect shipment condition data.
2. ESP32 processes readings locally.
3. Trends, duration and sensor relationships are evaluated.
4. The system assigns a risk classification.
5. Normal and warning conditions generate periodic summaries.
6. Critical events trigger immediate transmission attempts.
7. Data is buffered locally during connectivity failures.
8. Buffered records are synchronized after connectivity returns.
9. Records are marked as uploaded only after cloud acknowledgement.

## Proposed Risk Classification

| Status | Description | Communication |
|---|---|---|
| NORMAL | Conditions within configured limits | 20-second summary |
| WARNING | Potential risk or abnormal trend | 20-second summary |
| CRITICAL | Severe or sustained abnormal condition | Immediate transmission attempt |

Risk limits will be configurable according to the medicine's
specified storage requirements.

## Proposed Innovation

The system combines context-aware anomaly detection, edge processing,
event-based communication and offline-resilient data storage within
a portable pharmaceutical transport box.

Rather than relying exclusively on fixed temperature thresholds, the
system evaluates temperature trends alongside door status, humidity,
motion and exposure duration.

## Project Status

Currently in the planning and prototype development phase.

## Future Scope

- Product-specific risk profiles
- Predictive temperature excursion detection
- Adaptive sensor sampling
- Cellular or GNSS-based shipment location
- Fleet-level monitoring
- Battery health monitoring
- Multi-point temperature sensing

## Disclaimer

This is an academic prototype. It is not a validated pharmaceutical
monitoring device and does not independently determine medicine
potency, safety or suitability for use.
