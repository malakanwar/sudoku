# Sudoku 1v1 — WebSocket Server

Real-time multiplayer Sudoku server written in C++ using WebSocket++ and Boost.

---

## Files

| File | What it does |
|------|-------------|
| `main.cpp` | The C++ WebSocket server |
| `build.sh` | One-click build script for Mac |
| `client.html` | Browser test client — open in 2 tabs |
| `.vscode/tasks.json` | VSCode build + run tasks |

---

## How to run (step by step)

### 1. Open this folder in VSCode
File → Open Folder → select `sudoku-server`

### 2. Open the Terminal in VSCode
Terminal → New Terminal (or press Ctrl + `)

### 3. Make the build script executable
```bash
chmod +x build.sh
```

### 4. Build and run
```bash
bash build.sh
./server
```

You should see:
```
=============================
 Sudoku 1v1 Server
 Running on ws://localhost:9002
=============================
```

### 5. Test it
Open `client.html` in your browser (just double-click it).
Open it in a **second tab** too.

- Tab 1 → click **Connect** → click **Create room** → copy the 6-letter code
- Tab 2 → click **Connect** → paste the code → click **Join**
- Game starts automatically — click a cell then a number to make a move

---

## VSCode shortcut

Instead of typing commands, use:
- `Cmd + Shift + B` → builds the server
- `Cmd + Shift + P` → type "Run Task" → select "Run server"

---

## Message protocol

| Message | Direction | Meaning |
|---------|-----------|---------|
| `create` | Client → Server | Create a new room |
| `join:ROOMCODE` | Client → Server | Join an existing room |
| `move:ROOM,row,col,value` | Client → Server | Place a number |
| `ping` | Client → Server | Keep-alive check |
| `room_created:CODE` | Server → Client | Room created with this code |
| `player_joined` | Server → Both | Second player joined |
| `start:0,5,3,...` | Server → Both | Game starting, here is the board |
| `update:ROOM,row,col,val` | Server → Both | A move was made |
| `scores:140,110` | Server → Both | Updated scores |
| `invalid_move` | Server → Client | Cell was already filled |
| `error:room_not_found` | Server → Client | Room code does not exist |
| `pong` | Server → Client | Response to ping |

---

## Troubleshooting

**`websocketpp` not found**
```bash
brew install websocketpp
```

**`boost` not found**
```bash
brew install boost
```

**`clang++: command not found`**
```bash
xcode-select --install
```

**Port 9002 already in use**
```bash
lsof -i :9002
kill -9 <PID>
```
