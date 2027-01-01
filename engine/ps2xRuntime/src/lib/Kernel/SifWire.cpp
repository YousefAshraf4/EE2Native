#include "Stubs/Common.h"
#include "SifWire.h"
#include "Syscalls/FileIO.h"
#include "Syscalls/System.h"
#include "../ps2_iop_transport.h"
#include "runtime/ee_scheduler.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ps2_sif_wire
{
    namespace
    {
        constexpr uint32_t kCommandBuffer = 0x3FFF0000u;
        constexpr uint32_t kServerBase = 0x3F000000u; // one 64-byte slot for each service
        constexpr uint32_t kBufferBase = 0x40000000u; // 1 MB for each service
        constexpr uint32_t kMaxServices = 256u;
        constexpr size_t kPacketMax = 128u;

        constexpr uint32_t kChangeAddress = 0x80000000u;
        constexpr uint32_t kSetRegister = 0x80000001u;
        constexpr uint32_t kInitialise = 0x80000002u;
        constexpr uint32_t kReset = 0x80000003u;
        constexpr uint32_t kEnd = 0x80000008u;
        constexpr uint32_t kBind = 0x80000009u;
        constexpr uint32_t kCall = 0x8000000Au;
        constexpr uint32_t kReadData = 0x8000000Cu;

        constexpr uint32_t kFileIo = 0x80000001u;
        constexpr uint32_t kIopHeap = 0x80000003u;
        constexpr uint32_t kLoadFile = 0x80000006u;

        // A service that may still be starting is reported missing this many times before it gets an answer
        // anyway: programs ask in a loop, and one without an answer would never end.
        constexpr uint32_t kPatience = 32u;

        using Packet = std::array<uint32_t, kPacketMax / 4u>;

        struct State
        {
            uint32_t eeBuffer = 0u;
            bool awaitingChannel = false;
            std::deque<Packet> outgoing;
            std::vector<uint32_t> services;                    // index -> service id
            std::unordered_map<uint32_t, uint32_t> refusals;   // service id -> times reported missing
            std::unordered_set<uint64_t> reported;
            uint32_t dataSource = 0u;                          // where the data for the next call lies
            uint32_t dataTarget = 0u;
        };
        State g_state;

        uint32_t word(const uint8_t *rdram, uint32_t address)
        {
            uint32_t value = 0u;
            if (const uint8_t *p = getConstMemPtr(rdram, address))
                std::memcpy(&value, p, sizeof(value));
            return value;
        }

        void setWord(uint8_t *rdram, uint32_t address, uint32_t value)
        {
            if (address == 0u)
                return;
            if (uint8_t *p = getMemPtr(rdram, address))
                std::memcpy(p, &value, sizeof(value));
        }

        std::string text(const uint8_t *rdram, uint32_t address, uint32_t limit)
        {
            std::string result;
            for (uint32_t i = 0u; i < limit; ++i)
            {
                const uint8_t *p = getConstMemPtr(rdram, address + i);
                if (!p || *p == 0u)
                    break;
                result.push_back(static_cast<char>(*p));
            }
            return result;
        }

        std::vector<uint8_t> bytes(const uint8_t *rdram, uint32_t address, uint32_t size)
        {
            std::vector<uint8_t> result(size);
            for (uint32_t i = 0u; i < size; ++i)
            {
                const uint8_t *p = getConstMemPtr(rdram, address + i);
                result[i] = p ? *p : 0u;
            }
            return result;
        }

        void queue(uint32_t command, uint32_t option, std::initializer_list<uint32_t> payload)
        {
            Packet packet{};
            packet[0] = static_cast<uint32_t>((16u + payload.size() * 4u + 15u) & ~15u); // no extra data
            packet[2] = command;
            packet[3] = option;
            std::copy(payload.begin(), payload.end(), packet.begin() + 4);
            g_state.outgoing.push_back(packet);
        }

        using Syscall = void (*)(uint8_t *, R5900Context *, PS2Runtime *);

        uint32_t callSyscall(Syscall function, uint8_t *rdram, const R5900Context *ctx, PS2Runtime *runtime,
                             std::initializer_list<uint32_t> arguments)
        {
            R5900Context scratch = *ctx;
            int reg = 4;
            for (const uint32_t argument : arguments)
            {
                SET_GPR_U32(&scratch, reg, argument); // a macro that uses its arguments more than once
                ++reg;
            }
            function(rdram, &scratch, runtime);
            return getRegU32(&scratch, 2);
        }

        uint32_t fileCall(uint32_t function, uint8_t *rdram, const R5900Context *ctx, PS2Runtime *runtime, uint32_t a)
        {
            using namespace ps2_syscalls;
            const auto arg = [&](uint32_t offset)
            { return word(rdram, a + offset); };
            switch (function)
            {
            case 0: // {mode, name}
                return callSyscall(fioOpen, rdram, ctx, runtime, {a + 4u, arg(0)});
            case 1:
                return callSyscall(fioClose, rdram, ctx, runtime, {arg(0)});
            case 2: // {fd, buffer, size, where to report the unaligned ends}
            {
                const uint32_t count = callSyscall(fioRead, rdram, ctx, runtime, {arg(0), arg(4), arg(8)});
                setWord(rdram, arg(12), 0u); // everything is in place, so there are no ends left to copy
                setWord(rdram, arg(12) + 4u, 0u);
                return count;
            }
            case 3: // {fd, buffer, size, ...}
                return callSyscall(fioWrite, rdram, ctx, runtime, {arg(0), arg(4), arg(8)});
            case 4:
                return callSyscall(fioLseek, rdram, ctx, runtime, {arg(0), arg(4), arg(8)});
            case 6:
                return callSyscall(fioRemove, rdram, ctx, runtime, {a});
            case 7:
                return callSyscall(fioMkdir, rdram, ctx, runtime, {a});
            case 8:
                return callSyscall(fioRmdir, rdram, ctx, runtime, {a});
            case 12: // {status buffer, name}
                return callSyscall(fioGetstat, rdram, ctx, runtime, {a + 4u, arg(0)});
            default:
                return static_cast<uint32_t>(-1);
            }
        }

        // {argument size, -, path[252], arguments[252]} -> {module id, result of its start function}
        void loadModule(uint32_t function, uint8_t *rdram, PS2Runtime *runtime, uint32_t a, uint32_t (&result)[2])
        {
            if (function == 0u || function == 4u)
            {
                const uint32_t size = std::min<uint32_t>(word(rdram, a), 252u);
                const std::vector<uint8_t> arguments = bytes(rdram, a + 260u, size);
                const auto loaded = runtime->loadIopModule(text(rdram, a + 8u, 252u), arguments.data(), size);
                result[0] = loaded.handled && loaded.moduleId > 0 ? static_cast<uint32_t>(loaded.moduleId)
                                                                  : static_cast<uint32_t>(-203); // no such file
            }
            else if (function == 6u)
            {
                const uint32_t size = std::min<uint32_t>(word(rdram, a + 4u), 252u);
                const std::vector<uint8_t> arguments = bytes(rdram, a + 260u, size);
                const auto loaded = runtime->loadIopModuleBuffer(word(rdram, a), arguments.data(), size);
                result[0] = loaded.handled && loaded.moduleId > 0 ? static_cast<uint32_t>(loaded.moduleId)
                                                                  : static_cast<uint32_t>(-201); // not a module
            }
            else if (function == 10u)
            {
                const int32_t id = runtime->findIopModuleByAddress(word(rdram, a));
                result[0] = id > 0 ? static_cast<uint32_t>(id) : static_cast<uint32_t>(-202);
            }
            else
            {
                result[0] = static_cast<uint32_t>(-202); // unknown module
            }
        }

        // {-, -, path[252], section[252]} -> {entry, gp}, or zeros if it is not there
        void loadProgram(uint8_t *rdram, const R5900Context *ctx, PS2Runtime *runtime, uint32_t a, uint32_t (&result)[2])
        {
            // The system call leaves four words. They go over the request for a moment: the caller may use it again.
            const std::array<uint32_t, 4> request = {word(rdram, a), word(rdram, a + 4u), word(rdram, a + 8u), word(rdram, a + 12u)};
            if (callSyscall(ps2_syscalls::SifLoadElfPart, rdram, ctx, runtime, {a + 8u, a + 260u, a}) != 0u)
                return;
            result[0] = word(rdram, a);
            result[1] = word(rdram, a + 4u);
            for (uint32_t i = 0u; i < request.size(); ++i)
                setWord(rdram, a + i * 4u, request[i]);
        }

        uint32_t heapCall(uint32_t function, uint8_t *rdram, const R5900Context *ctx, PS2Runtime *runtime, uint32_t a)
        {
            if (function == 1u)
                return runtime->allocateIopMemory(word(rdram, a), 64u);
            if (function == 2u)
                return runtime->freeIopMemory(word(rdram, a)) ? 0u : static_cast<uint32_t>(-1);
            if (function != 3u) // {address, path}: load a file there
                return static_cast<uint32_t>(-1);
            const int32_t file = static_cast<int32_t>(
                callSyscall(ps2_syscalls::fioOpen, rdram, ctx, runtime, {a + 4u, PS2_FIO_O_RDONLY}));
            if (file < 0)
                return static_cast<uint32_t>(-1);
            std::vector<uint8_t> block(0x10000u);
            uint32_t to = word(rdram, a);
            int64_t count = 0;
            bool stored = true;
            while (stored && (count = runtime->vfs().read(file, block.data(), block.size())) > 0)
            {
                stored = runtime->writeIopMemory(to, block.data(), static_cast<size_t>(count));
                to += static_cast<uint32_t>(count);
            }
            runtime->vfs().close(file);
            return stored && count == 0 ? 0u : static_cast<uint32_t>(-1);
        }

        bool builtIn(uint32_t sid)
        {
            return sid == kFileIo || sid == kIopHeap || sid == kLoadFile;
        }

        void bind(const uint32_t *p, PS2Runtime *runtime)
        {
            const uint32_t sid = p[8];
            uint32_t server = 0u, buffer = 0u;
            if (builtIn(sid) || PS2IopTransport::canBindRpc(runtime, sid) || g_state.refusals[sid]++ >= kPatience)
            {
                const auto found = std::find(g_state.services.begin(), g_state.services.end(), sid);
                const uint32_t index = static_cast<uint32_t>(found - g_state.services.begin());
                if (found == g_state.services.end() && index < kMaxServices)
                    g_state.services.push_back(sid);
                if (index < kMaxServices)
                {
                    server = kServerBase + index * 64u;
                    buffer = kBufferBase + (index << 20u);
                }
            }
            queue(kEnd, p[3], {p[4], p[5], p[6], p[7], kBind, server, buffer, buffer + 0x80000u});
        }

        void call(const uint32_t *p, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            const uint32_t client = p[7], function = p[8], sendSize = p[9], receive = p[10], receiveSize = p[11];
            const uint32_t index = (p[13] - kServerBase) / 64u;
            const uint32_t sid = index < g_state.services.size() ? g_state.services[index] : 0u;
            const bool hasData = sendSize != 0u && g_state.dataTarget == kBufferBase + (index << 20u);
            const uint32_t data = hasData ? g_state.dataSource : 0u;
            uint32_t result[2] = {0u, 0u};
            bool answered = true;
            runtime->eeScheduler().noteIopRequest();

            if (sid == kFileIo)
                result[0] = data ? fileCall(function, rdram, ctx, runtime, data) : 0u;
            else if (sid == kLoadFile && data && function == 1u)
                loadProgram(rdram, ctx, runtime, data, result);
            else if (sid == kLoadFile && data)
                loadModule(function, rdram, runtime, data, result);
            else if (sid == kIopHeap)
                result[0] = data ? heapCall(function, rdram, ctx, runtime, data) : 0u;
            else
            {
                ps2x::iop::RpcRequest request{};
                request.clientAddress = client;
                request.sid = sid;
                request.function = function;
                request.send = {data, sendSize};
                request.receive = {receive, receiveSize};
                const ps2x::iop::RpcResult answer = PS2IopTransport::handleRpc(runtime, rdram, ctx, request);
                answered = false;
                if (answer.handled)
                {
                    if (answer.resultAddress != 0u && answer.resultAddress != receive)
                    {
                        const std::vector<uint8_t> copy = bytes(rdram, answer.resultAddress, receiveSize);
                        for (uint32_t i = 0u; i < receiveSize; ++i)
                            if (uint8_t *to = getMemPtr(rdram, receive + i))
                                *to = copy[i];
                    }
                }
                else
                {
                    if (g_state.reported.insert((uint64_t(sid) << 32u) | function).second && g_state.reported.size() <= 64u)
                        std::cerr << "[IOP/RPC trace:unhandled] sid=0x" << std::hex << sid << " rpc=0x" << function
                                  << " pc=0x" << getRegU32(ctx, 31) << std::dec << std::endl;
                    for (uint32_t i = 0u; i < receiveSize; ++i)
                        if (uint8_t *to = getMemPtr(rdram, receive + i))
                            *to = 0u;
                }
            }
            for (uint32_t i = 0u; answered && i < 2u && (i + 1u) * 4u <= receiveSize; ++i)
                setWord(rdram, receive + i * 4u, result[i]);

            if (p[12] != 0u)
                queue(kEnd, p[3], {p[4], p[5], p[6], client, kCall, p[13], 0u, 0u});
            else
                setWord(rdram, p[5] + 16u, 0u); // nobody waits; only give the packet back
        }

        void command(const uint32_t *p, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            switch (p[2])
            {
            case kChangeAddress:
                g_state.eeBuffer = p[4];
                break;
            case kInitialise:
                if (p[3] == 0u)
                {
                    g_state.eeBuffer = p[4];
                    g_state.awaitingChannel = false;
                    g_state.outgoing.clear();
                }
                else
                {
                    queue(kSetRegister, 0u, {0u, 1u}); // "the RPC side is up"
                }
                break;
            case kReset:
                PS2IopTransport::reset(runtime);
                g_state.outgoing.clear();
                g_state.eeBuffer = 0u;
                g_state.refusals.clear();
                break;
            case kBind:
                bind(p, runtime);
                break;
            case kCall:
                call(p, rdram, ctx, runtime);
                break;
            case kReadData:
            {
                std::vector<uint8_t> data(std::min<uint32_t>(p[10], 0x200000u));
                if (runtime->readIopMemory(p[8], data.data(), data.size()))
                    for (uint32_t i = 0u; i < data.size(); ++i)
                        if (uint8_t *to = getMemPtr(rdram, p[9] + i))
                            *to = data[i];
                runtime->noteLoaded(p[9], data.size());
                queue(kEnd, p[3], {p[4], p[5], p[6], p[7], kReadData, 0u, 0u, 0u});
                break;
            }
            default:
                break; // SET_SREG, and commands for the game's own modules
            }
        }
    }

    void reset()
    {
        g_state = {};
    }

    bool active()
    {
        return g_state.eeBuffer != 0u;
    }

    bool ownsAddress(uint32_t address)
    {
        return address == kCommandBuffer || (address >= kBufferBase && address < kBufferBase + (kMaxServices << 20u));
    }

    void receive(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, uint32_t source, uint32_t address, uint32_t size)
    {
        if (address != kCommandBuffer)
        {
            g_state.dataSource = source;
            g_state.dataTarget = address;
            return;
        }
        Packet packet{};
        const std::vector<uint8_t> raw = bytes(rdram, source, std::min<uint32_t>(size, kPacketMax));
        std::memcpy(packet.data(), raw.data(), raw.size());
        command(packet.data(), rdram, ctx, runtime);
        g_state.dataTarget = 0u;
    }

    void pump(uint8_t *rdram, PS2Runtime *runtime)
    {
        if (g_state.awaitingChannel || g_state.eeBuffer == 0u || g_state.outgoing.empty())
            return;
        const Packet &packet = g_state.outgoing.front();
        for (uint32_t i = 0u; i < (packet[0] & 0xFFu) / 4u; ++i)
            setWord(rdram, g_state.eeBuffer + i * 4u, packet[i]);
        if (runtime->eeScheduler().dispatchIrq(true, 5u))
        {
            g_state.outgoing.pop_front();
            g_state.awaitingChannel = true;
        }
        else
        {
            setWord(rdram, g_state.eeBuffer, 0u); // no handler yet: try again later
        }
    }

    void channelReady(uint8_t *rdram, PS2Runtime *runtime)
    {
        g_state.awaitingChannel = false;
        pump(rdram, runtime);
    }

    bool readRegister(uint32_t reg, uint32_t &value)
    {
        if (reg == 2u)
            value = kCommandBuffer;
        else if (reg == 4u)
            value = 0x70000u; // SIF ready, commands ready, start-up finished
        else
            return false;
        return true;
    }
}
