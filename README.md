# Linux UART Demonstration using termios

## Overview
This project is a Linux UART communication demo written in C using the `termios` API.

The program:
- opens a UART device
- configures baud rate, data bits, parity, and stop bits
- sends a test message
- waits for incoming data using `select()` with a timeout
- reads and prints received data
- handles errors such as invalid device paths and permission issues

---

## Features
- Language: C
- Platform: Linux (Ubuntu)
- Uses POSIX `termios` API
- UART configuration (8N1)
- Timeout-based receive using `select()`
- Clean error handling
- Well-structured and commented code

---

## UART Configuration
- Baud rate: user-defined (example: 115200)
- Data bits: 8
- Parity: none
- Stop bits: 1
- Flow control: disabled

---

## How It Works

### 1. Open UART Device
The program opens a UART device such as:
- `/dev/ttyUSB0`
- `/dev/ttyS0`
- `/dev/ttyACM0`

### 2. Configure UART
Implemented in:
```c
configure_uart()
