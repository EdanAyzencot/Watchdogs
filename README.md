# Watchdog – Mutual Process Monitoring System

A Linux-based watchdog framework implemented in C that provides symmetric process monitoring and automatic recovery between a client process and a watchdog process.

The project was designed as part of low-level systems programming training, focusing on:

- Process management
- Signals
- IPC
- Scheduling
- Fault tolerance
- Recovery mechanisms
- Linux systems programming

---

# Overview

The system creates two cooperating processes:

- Client Process
- Watchdog Process

Both processes continuously monitor each other using heartbeat signals.

If one process crashes, freezes, or stops responding, the other process automatically revives it using `fork()` and `exec()`.

This creates a symmetric self-healing monitoring system.

---

# Features

- Symmetric watchdog architecture
- Automatic process recovery
- Heartbeat monitoring
- Signal-based IPC
- Scheduler-based periodic tasks
- Process revival using `fork` + `exec`
- Fault detection
- Linux/POSIX APIs
- Modular architecture
- Custom UID system
- Clean separation between:
  - include/
  - src/
  - test/

---

# Architecture

```text
+-------------------+
|   Client Process  |
+-------------------+
          |
          | Heartbeats (signals)
          |
          v
+-------------------+
| Watchdog Process  |
+-------------------+

If one process dies:
    -> The other revives it
