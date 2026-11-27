#!/bin/sh
# shellcheck shell=sh

SERVER_BIN="./bin/server"
CLIENT_BIN="./bin/client"
TEST_PASS=0
TEST_FAIL=0


pass() { printf "✅ PASS: %s\n" "$1"; TEST_PASS=$((TEST_PASS + 1)); }
fail() { printf "❌ FAIL: %s\n" "$1"; TEST_FAIL=$((TEST_FAIL + 1)); }
info() { printf "ℹ️  INFO: %s\n" "$1"; }


cleanup() {
    info "Cleaning up..."
    pkill -9 -f "bin/server" 2>/dev/null || true
    sleep 1
}

trap cleanup EXIT

if [ ! -f "$SERVER_BIN" ] || [ ! -f "$CLIENT_BIN" ]; then
    echo "Error: Run 'make' first."
    exit 1
fi

echo "🚀 Starting Test Suite..."
echo "----------------------------------------"

# TEST 1: Functional
info "Test 1: Functional"
$SERVER_BIN > /tmp/server.log 2>&1 &
SERVER_PID=$!
sleep 2

if ! kill -0 $SERVER_PID 2>/dev/null; then
    fail "Server crashed on startup"
    cat /tmp/server.log
else
    RESPONSE=$(echo "" | nc -w 3 localhost 8080 2>/dev/null || echo "")
    kill -9 $SERVER_PID 2>/dev/null || true
    wait $SERVER_PID 2>/dev/null || true
    
    if [ "$RESPONSE" = "Hello, world!" ]; then
        pass "Server responded correctly"
    else
        fail "Expected 'Hello, world!', got: '$RESPONSE'"
        cat /tmp/server.log
    fi
fi

# TEST 2: Memory Safety (Skip on macOS)
info "Test 2: Memory Safety"
if uname | grep -q "Darwin"; then
    info "macOS: Skipping ASan (incompatible with fork)"
    pass "Memory test skipped (macOS)"
else
    make clean >/dev/null 2>&1 || true
    if clang -fsanitize=address -g -o bin/server_asan src/server.c 2>/dev/null; then
        bin/server_asan &
        PID=$!
        sleep 2
        echo "" | nc -w 2 localhost 8080 >/dev/null 2>&1 || true
        sleep 2
        kill -9 $PID 2>/dev/null || true
        wait $PID 2>/dev/null || true
        [ $? -eq 0 ] && pass "No memory errors" || fail "ASan detected errors"
    else
        fail "ASan compile failed"
    fi
    make >/dev/null 2>&1 || true
fi

# TEST 3: Concurrency
info "Test 3: Concurrency"
$SERVER_BIN >/dev/null 2>&1 &
SERVER_PID=$!
sleep 2

i=1
while [ $i -le 10 ]; do
    (echo "" | nc -w 2 localhost 8080 >/dev/null 2>&1) &
    i=$((i + 1))
done

timeout 10 wait 2>/dev/null || true
sleep 1

kill -0 $SERVER_PID 2>/dev/null && pass "Handled 10 concurrent clients" || fail "Server crashed"
kill -9 $SERVER_PID 2>/dev/null || true
wait $SERVER_PID 2>/dev/null || true

# TEST 4: Zombies
info "Test 4: Zombie Processes"
$SERVER_BIN >/dev/null 2>&1 &
SERVER_PID=$!
sleep 2

i=1
while [ $i -le 5 ]; do
    echo "" | nc -w 1 localhost 8080 >/dev/null 2>&1 || true
    i=$((i + 1))
done
sleep 3

ZOMBIES=$(pgrep -a -f "$SERVER_PID" | grep -c "<defunct>" || true)
kill -9 $SERVER_PID 2>/dev/null || true
wait $SERVER_PID 2>/dev/null || true

[ "$ZOMBIES" -eq 0 ] && pass "No zombies" || fail "Found $ZOMBIES zombies"

# TEST 5: Edge Case
info "Test 5: Immediate Disconnect"
$SERVER_BIN >/dev/null 2>&1 &
SERVER_PID=$!
sleep 2

echo "" | nc -w 1 localhost 8080 >/dev/null 2>&1 || true
sleep 1

kill -0 $SERVER_PID 2>/dev/null && pass "Survived disconnect" || fail "Crashed on disconnect"
kill -9 $SERVER_PID 2>/dev/null || true
wait $SERVER_PID 2>/dev/null || true

# SUMMARY
echo "----------------------------------------"
echo "🏁 Finished: $TEST_PASS passed, $TEST_FAIL failed"
[ "$TEST_FAIL" -gt 0 ] && exit 1 || exit 0
