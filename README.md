# MIT HOSPITAL — Patient Reception & Triage System (VS Code Ready)

A full-stack Hospital Patient Management System combining a **C core engine**, **Python backend server**, **C file handling storage**, and a clean **HTML/CSS/JavaScript** clinical reception frontend with a custom SVG medical crest logo.

## Project Structure

```text
MIT_Hospital_VSCode/
├── .vscode/
│   ├── tasks.json           # One-click VS Code Run Tasks (Ctrl+Shift+B)
│   └── settings.json        # Editor formatting settings
├── backend/
│   ├── hospital_engine.c    # Core C engine (Circular Doubly Linked List + Stack + File I/O)
│   └── server.py            # Python 3 HTTP bridge (auto-compiles C code, zero pip installs)
├── frontend/
│   ├── index.html           # MIT HOSPITAL Reception & Triage Desk UI
│   ├── styles.css           # Clean clinical light-mode stylesheet
│   ├── app.js               # Connects to Python -> C API (with offline fallback)
│   └── logo.svg             # Custom navy-to-teal shield & heartbeat crest logo
├── data/
│   ├── patients.txt         # Waiting queue stored by C file handling
│   └── history.txt          # Discharged stack stored by C file handling
├── run_windows.bat          # Windows quick-launch script
├── run_mac_linux.sh         # macOS / Linux quick-launch script
└── README.md
```

## How to Run in VS Code

1. **Extract** `MIT_Hospital_VSCode.zip`.
2. Open **VS Code** → **File** → **Open Folder...** → select `MIT_Hospital_VSCode`.
3. Make sure **Python 3** and **GCC** (MinGW on Windows, Xcode CLI on macOS, or `gcc` on Linux) are installed.
4. **Option A (Fastest — One-Click Task):**
   - Press `Ctrl + Shift + B` (Windows/Linux) or `Cmd + Shift + B` (macOS) to launch **MIT Hospital: Start Full-Stack Web Server**.
5. **Option B (VS Code Terminal):**
   - Open Terminal (`Ctrl + ~`) and run:
     - **Windows:** `python backend/server.py`
     - **macOS / Linux:** `python3 backend/server.py`
6. Open your browser to **http://127.0.0.1:5050**.

## How to Run the C Program Standalone (Console Demo)

Press `Ctrl + Shift + P` → **Tasks: Run Task** → **MIT Hospital: Run Standalone C Console Demo**, or run:

```bash
gcc backend/hospital_engine.c -Wall -Wextra -O2 -o backend/hospital_engine
./backend/hospital_engine
```

*(On Windows: `.\backend\hospital_engine.exe`)*

## Technology Stack

| Component | Technology |
| :--- | :--- |
| Main Programming Language | C (`backend/hospital_engine.c`) |
| Primary Data Structure | Circular Doubly Linked List (Priority Patient Queue) |
| Discharge History & Undo | Stack (LIFO) |
| Storage | C File Handling (`data/patients.txt`, `data/history.txt`) |
| Backend Integration | Python 3 (`backend/server.py`, standard library only) |
| Frontend | HTML5, CSS3, JavaScript (`frontend/`) |
