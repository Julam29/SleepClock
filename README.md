# SleepClock — Smart Bedtime Clock

> An embedded smart alarm clock built on the **BeagleY-AI** that reinforces focus and positive bedtime routines by isolating digital distractions, rewarding consistent sleep habits, and integrating seamlessly with Google Calendar.

Developed as a third-year **ENSC 351 (Embedded Systems)** project at Simon Fraser University.

## SleepClock Enclosure
![SleepClock](media/SleepClock_Enclosure.png)
* LCD Screen display on the left side
* Humidifer compartment on the right
* Joystick shown in the middle, which is able to interact with the UI
* Phone keeping station on the top of the enclosure

<!-- ---

## 📖 Table of Contents
- [Project Overview](#-project-overview)
- [How It Works](#-how-it-works)
  - [Bedtime Habit Reinforcement](#1-bedtime-habit-reinforcement-reward-vs-punishment)
  - [Dual Wake-Up Alarm Engine](#2-dual-wake-up-alarm-engine)
- [System Architecture](#-system-architecture)
- [Feature Table](#-feature-table)
- [Hardware Implementation & Circuit Design](#-hardware-implementation--circuit-design)
- [Software Dependencies & Libraries](#-software-dependencies--libraries)
- [Getting Started](#-getting-started)
  - [1. Hardware Wiring & Setup](#1-hardware-wiring--setup)
  - [2. Google Calendar OAuth Configuration](#2-google-calendar-oauth-configuration)
  - [3. Building and Running](#3-building-and-running)
- [3D Printed Enclosure](#-3d-printed-enclosure)
- [Societal Impact & Reflection](#-societal-impact--reflection)
- [Team Members & Contributions](#-team-members--contributions)

--- -->

## Project Overview

Smartphones have become the default bedside alarm clock for millions of people. Having a phone within arm’s reach at night fuels late-night dopamine loops—social media doom-scrolling, notifications, and blue light exposure that degrades sleep quality and delays sleep onset.

**SleepClock** solves this by physically and digitally separating you from your phone at bedtime:
* **Dopamine Isolation:** To build a sleep streak and receive comfort rewards, your phone must be docked inside the clock's physical compartment.
* **Positive Conditioning:** An on-time bedtime turns on an integrated scented ultrasonic humidifier to promote relaxation.
* **Accountability:** Missing bedtime resets your streak and triggers an alert until the phone is docked.
* **Smart Schedule Integration:** Pulls your schedule directly from **Google Calendar** while maintaining offline physical alarm capabilities in case of power or internet disruptions.

---

## 🔄 How It Works

### 1. Bedtime Habit Reinforcement (Reward vs. Punishment)
At the user's scheduled bedtime (default: `23:00`):
* **Reward (Phone Docked):**  
  If the phone is detected inside the charging/detection compartment:
  * Sleep streak increments by **+1** (persisted to disk).
  * The 5V scented ultrasonic humidifier turns **ON** automatically to create a restful sleep environment.
* **Punishment (Phone Missing):**  
  If the phone is not docked at bedtime:
  * The streak immediately **resets to 0**.
  * The humidifier remains **OFF**.
  * A continuous punishment audio alert loops through the speaker until the phone is physically placed into the dock.

---

### 2. Dual Wake-Up Alarm Engine
SleepClock merges cloud scheduling with standalone offline resilience:
1. **Google Calendar Cloud Alarms:** Automatically fetches any timed event containing `"alarm"` in its title via Google Calendar API v3 (OAuth 2.0). Up to 250 entries are stored in a local offline cache (`calendar_cache.txt`).
2. **Local Physical Alarms:** Configured directly on the touchscreen via an on-screen numeric keypad and Month/Day/Year picker with flexible repeat rules (`Every day`, `Weekdays`, `Weekends`, `Once`).

When an alarm triggers:
* The humidifier powers off.
* The selected wake-up audio track streams continuously through the speaker.
* A fullscreen **ALARM RINGING** modal activates on the LCD, allowing the user to **Snooze (5 min)** or **Dismiss** (which automatically calculates and schedules the next recurring day).

---

## System Architecture

SleepClock integrates four distinct programming languages into a unified, non-blocking embedded pipeline: