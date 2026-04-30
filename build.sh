#!/bin/bash

echo "=============================="
echo " Sudoku 1v1 — Mac Build Script"
echo "=============================="

# Detect chip (Apple Silicon vs Intel)
ARCH=$(uname -m)
if [ "$ARCH" = "arm64" ]; then
    BREW_PREFIX="/opt/homebrew"
    echo "[info] Apple Silicon Mac detected"
else
    BREW_PREFIX="/usr/local"
    echo "[info] Intel Mac detected"
fi

# Check Homebrew
if ! command -v brew &> /dev/null; then
    echo "[install] Installing Homebrew..."
    /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
fi

# Check Boost
if ! brew list boost &> /dev/null; then
    echo "[install] Installing Boost..."
    brew install boost
else
    echo "[ok] Boost already installed"
fi

# Check WebSocket++
if ! brew list websocketpp &> /dev/null; then
    echo "[install] Installing WebSocket++..."
    brew install websocketpp
else
    echo "[ok] WebSocket++ already installed"
fi

echo ""
echo "[build] Compiling main.cpp..."

clang++ main.cpp -o server \
    -std=c++17 \
    -I"$BREW_PREFIX/include" \
    -I"$BREW_PREFIX/include/mongocxx/v_noabi" \
    -I"$BREW_PREFIX/include/bsoncxx/v_noabi" \
    -L"$BREW_PREFIX/lib" \
    -lboost_system \
    -lmongocxx \
    -lbsoncxx \
    -lpthread

if [ $? -eq 0 ]; then
    echo ""
    echo "[success] Build complete!"
    echo "[run]     ./server"
    echo ""
else
    echo ""
    echo "[error] Build failed. Check the errors above."
    echo "[tip]   Make sure boost and websocketpp are installed:"
    echo "        brew install boost websocketpp"
fi
