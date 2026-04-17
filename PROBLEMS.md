# NetStack Issues List

## Critical Issues

### 1. Chat Message Null-Termination Bug
**Location:** `src/server/packet.c:158-190` (Packet_H_Message function)

**Problem:**
- The server constructs chat messages with `<PlayerName> message` format
- The buffer allocation uses `MemAlloc(nameLen + 3 + 64 + 1)` but only zero-initializes the first `nameLen + 3` bytes
- The message is copied with `memcpy(&sentMessage[nameLen + 3], message, TextLength(message))`
- The null terminator is placed at `sentMessage[nameLen + 3 + 64] = 0`, which is beyond where the actual message ends if `TextLength(message) < 64`
- This leaves garbage bytes between the end of the actual message and the null terminator

**Impact:**
- Clients receive corrupted strings with random bytes after the intended message
- `TextLength()` on the client may read past valid data
- Chat messages appear garbled or cause parsing errors

**Fix Applied:**
- Added `memset(sentMessage, 0, nameLen + 3 + 64 + 1)` to zero-initialize the entire buffer
- Place null terminator at `sentMessage[nameLen + 3 + msgLen] = 0` where `msgLen = TextLength(message)`

### 2. Missing Packet Length Definition (Client-Side)
**Location:** `src/client/networking/packet.c:25-31` (Packet_Lengths array)

**Problem:**
- The client's `Packet_Lengths` array only defines lengths for opcodes 0-4
- Opcode 5 (message receive from server) is missing from the array
- If `Packet_GetLength(5)` is called, it reads uninitialized memory

**Impact:**
- Potential undefined behavior when processing message packets
- Could cause memory corruption or crashes

**Fix Applied:**
- Added entry `65, //5 - Message (1 + 64)` to the Packet_Lengths array

### 3. Use-After-Free in Client Chat Handling
**Location:** `src/client/networking/packet.c:260-265` (Packet_H_Message function)

**Problem:**
- `Packet_H_Message` calls `Chat_AddLine(message)` then `MemFree(message)`
- `Chat_AddLine` stores the pointer in `chatLines` array for later rendering
- The freed memory is later accessed when drawing chat messages
- This causes random strings or corruption as freed memory is reused

**Impact:**
- Chat messages display random garbage instead of intended text
- Memory corruption potential
- Inconsistent chat display

**Fix Applied:**
- Removed `MemFree(message)` call after `Chat_AddLine(message)`
- `Chat_AddLine` now properly owns the string and will free it when replaced

### 4. Memory Leak in World_Broadcast
**Location:** `src/server/world.c:348-361` (World_Broadcast function) and `src/server/world.c:364-376` (World_BroadcastExcluding)

**Problem:**
- `World_Broadcast` allocates packet copies with `malloc(packetLength)` for each player
- These copies are passed to `Network_Send`, but `Network_Send` does not free them
- `Server_Send` creates ENet packets but doesn't free the original buffer
- Each broadcasted packet leaks memory for each connected player

**Impact:**
- Memory leaks accumulate with every chat message, block update, entity movement, etc.
- Server memory grows unbounded over time
- Eventually leads to out-of-memory crashes

**Fix Applied:**
- Added `free(packetCopy)` after `Network_Send` call in both `World_Broadcast` and `World_BroadcastExcluding`
- Each packet copy is now properly freed after being sent to each player

## Additional Concerns

### 5. Packet Splitting Logic in World_SendMessage
**Location:** `src/server/world.c:336-344` (World_SendMessage function)

**Potential Issue:**
- Messages longer than 64 characters are split into 64-byte chunks
- The splitting uses `TextSubtext(message, i * 64, 64)` which may cut multibyte UTF-8 characters
- No reassembly mechanism on client side

**Impact:**
- Messages with multibyte characters (emojis, non-ASCII) may be corrupted
- Long messages appear as multiple separate chat lines

### 6. Missing Error Handling in Packet_ReadString
**Location:** `src/client/networking/packet.c:73-83` and `src/server/packet.c:73-83`

**Issue:**
- Both client and server `Packet_ReadString` functions read exactly `PACKET_STRING_SIZE` (64) bytes
- No bounds checking on `PacketReader_index`
- If packet is malformed or shorter than expected, will read out of bounds

**Impact:**
- Buffer over-read vulnerabilities
- Potential crashes from invalid memory access

## Testing Recommendations

1. **Chat System Test:** Send messages of varying lengths, including edge cases (empty, 64 chars, 65 chars)
2. **Memory Leak Test:** Monitor server memory usage while sending frequent chat messages
3. **Unicode Test:** Send messages with non-ASCII characters to check encoding handling
4. **Stress Test:** Connect multiple clients and flood chat to test packet queue limits

## Priority Order

1. **Critical:** Use-after-free in client chat handling (causes random strings)
2. **High:** Chat null-termination bug (causes string corruption)
3. **High:** Memory leak in World_Broadcast (server stability)
4. **Medium:** Missing packet length definition (potential undefined behavior)
5. **Low:** Packet splitting and error handling issues (edge cases)

## Fixes Applied

1. **Use-after-free:** Removed `MemFree(message)` in `Packet_H_Message` (client)
2. **Null-termination:** Added `memset` and proper null terminator in `Packet_H_Message` (server)
3. **Packet length:** Added opcode 5 definition in client `Packet_Lengths`
4. **Memory leaks:** Added `free(packetCopy)` in `World_Broadcast` and `World_BroadcastExcluding`

## Notes

All fixes should be tested with the existing test suite (`zig build test` or `zig build test-client`).
Memory leaks should be verified with tools like Valgrind or ASan.

Replay Attack Analysis:
The message handling in packet.c:166-198 (Packet_H_Message) shows:
- No sequence numbers, timestamps, or session tokens
- No duplicate detection
- Server just reads the 64-byte string and broadcasts it
To perform a replay attack:
1. Capture a message packet using a network sniffer (Wireshark, tcpdump, etc.)
2. The packet format for opcode 0x05 (Message) is:
   - Byte 0: 0x05 (opcode)
   - Bytes 1-64: null-padded message string
3. Replay the exact raw packet bytes to the server using a tool like netcat or a custom script
Example with nc:
# If you captured the packet as raw bytes, send it to the server
nc -u <server_ip> 7777 < packet_capture.bin
