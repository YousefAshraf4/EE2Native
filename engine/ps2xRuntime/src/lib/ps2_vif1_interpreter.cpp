// The two VIFs: they take a stream of VIFcodes and data and fill the memories of the vector units.
// Both work the same way; VIF1 can also start graphics transfers and has a double buffer.
//
// The rules that no manual states (what an UNPACK writes to the fields it has no data for, the order of
// the STCYCL blocks, how a VIF stops for an interrupt) follow recordings from a real PS2 in ps2autotests
// (tests/dma/vif).
#include "runtime/ps2_memory.h"
#include <algorithm>
#include <cstring>

namespace
{
    enum VifCommand : uint8_t
    {
        VIF_NOP = 0x00,
        VIF_STCYCL = 0x01,
        VIF_OFFSET = 0x02,
        VIF_BASE = 0x03,
        VIF_ITOP = 0x04,
        VIF_STMOD = 0x05,
        VIF_MSKPATH3 = 0x06,
        VIF_MARK = 0x07,
        VIF_FLUSHE = 0x10,
        VIF_FLUSH = 0x11,
        VIF_FLUSHA = 0x13,
        VIF_MSCAL = 0x14,
        VIF_MSCALF = 0x15,
        VIF_MSCNT = 0x17,
        VIF_STMASK = 0x20,
        VIF_STROW = 0x30,
        VIF_STCOL = 0x31,
        VIF_MPG = 0x4A,
        VIF_DIRECT = 0x50,
        VIF_DIRECTHL = 0x51,
    };

    constexpr uint32_t kStatPhase = 0x3u;        // VPS
    constexpr uint32_t kStatPhaseData = 0x1u;    // waits for the data of a VIFcode
    constexpr uint32_t kStatPhaseDecode = 0x2u;  // stands at a VIFcode
    constexpr uint32_t kStatMark = 1u << 6;      // MRK
    constexpr uint32_t kStatDoubleBuffer = 1u << 7; // DBF
    constexpr uint32_t kStatStopped = 1u << 8;   // VSS: stopped by FBRST.STP
    constexpr uint32_t kStatBroken = 1u << 9;    // VFS: stopped by FBRST.FBK
    constexpr uint32_t kStatIrqStall = 1u << 10; // VIS: stopped by the interrupt bit of a VIFcode
    constexpr uint32_t kStatIrq = 1u << 11;      // INT
    constexpr uint32_t kStatErrors = (1u << 12) | (1u << 13);
    constexpr uint32_t kStatStall = kStatStopped | kStatBroken | kStatIrqStall;

    constexpr uint32_t kErrMaskIrq = 1u << 0; // MII: the interrupt bit has no effect

    // A stalled VIF keeps what it is sent. A game that never resumes it must not fill the memory of the PC.
    constexpr size_t kMaxHeldBytes = 64u * 1024u * 1024u;

    constexpr uint8_t kGifFmtImage = 2u;

    void uploadMicroMemory(uint8_t *micro, uint32_t microSize, uint32_t address,
                           const uint8_t *data, uint32_t size)
    {
        const uint32_t firstSize = std::min(size, microSize - address);
        std::memcpy(micro + address, data, firstSize);
        if (firstSize < size)
            std::memcpy(micro, data + firstSize, size - firstSize);
    }

    // Reads one vector. `wData` is false when the data ends before the W field of a vector with three parts.
    using UnpackVector = void (*)(const uint8_t *source, bool wData, uint32_t (&out)[4]);

    template <typename Part, uint32_t Parts>
    void unpackVector(const uint8_t *source, bool wData, uint32_t (&out)[4])
    {
        auto part = [source](uint32_t index)
        {
            Part value;
            std::memcpy(&value, source + index * sizeof(Part), sizeof(Part));
            return static_cast<uint32_t>(static_cast<int32_t>(value));
        };
        if constexpr (Parts == 1u)
        {
            out[0] = out[1] = out[2] = out[3] = part(0u);
        }
        else if constexpr (Parts == 2u)
        {
            out[0] = out[2] = part(0u);
            out[1] = out[3] = part(1u);
        }
        else
        {
            out[0] = part(0u);
            out[1] = part(1u);
            out[2] = part(2u);
            // A vector with three parts gets the first part of the next vector as W.
            out[3] = (Parts == 4u || wData) ? part(3u) : 0u;
        }
    }

    void unpackColour(const uint8_t *source, bool, uint32_t (&out)[4])
    {
        uint16_t packed = 0u;
        std::memcpy(&packed, source, sizeof(packed));
        out[0] = (packed & 0x1Fu) << 3;
        out[1] = ((packed >> 5) & 0x1Fu) << 3;
        out[2] = ((packed >> 10) & 0x1Fu) << 3;
        out[3] = ((packed >> 15) & 0x1u) << 7;
    }

    struct UnpackFormat
    {
        UnpackVector read = nullptr;
        uint32_t bytes = 0u;     // of one vector in the data
        uint32_t partBytes = 0u; // of one of its parts
    };

    template <typename Signed, typename Unsigned>
    UnpackVector unpackerFor(uint32_t parts, bool zeroExtend)
    {
        switch (parts)
        {
        case 1u:
            return zeroExtend ? &unpackVector<Unsigned, 1u> : &unpackVector<Signed, 1u>;
        case 2u:
            return zeroExtend ? &unpackVector<Unsigned, 2u> : &unpackVector<Signed, 2u>;
        case 3u:
            return zeroExtend ? &unpackVector<Unsigned, 3u> : &unpackVector<Signed, 3u>;
        default:
            return zeroExtend ? &unpackVector<Unsigned, 4u> : &unpackVector<Signed, 4u>;
        }
    }

    UnpackFormat unpackFormat(uint8_t command, bool zeroExtend)
    {
        const uint32_t parts = ((command >> 2) & 0x3u) + 1u;
        switch (command & 0x3u)
        {
        case 0u:
            return {unpackerFor<int32_t, int32_t>(parts, false), parts * 4u, 4u};
        case 1u:
            return {unpackerFor<int16_t, uint16_t>(parts, zeroExtend), parts * 2u, 2u};
        case 2u:
            return {unpackerFor<int8_t, uint8_t>(parts, zeroExtend), parts, 1u};
        default:
            // V4-5 is the only format with this size that exists.
            return {&unpackColour, 2u, 2u};
        }
    }

    // How much of a GIF packet is complete.
    struct GifExtent
    {
        uint32_t completeBytes = 0u; // whole tags with all their data
        uint32_t missingImage = 0u;  // quadwords that the last tag, an IMAGE one, still waits for
    };

    GifExtent measureGifPacket(const uint8_t *data, uint32_t sizeBytes)
    {
        GifExtent extent;
        uint32_t offset = 0u;
        while (offset + 16u <= sizeBytes)
        {
            uint64_t tagLo = 0u;
            std::memcpy(&tagLo, data + offset, sizeof(tagLo));
            const uint64_t nloop = tagLo & 0x7FFFu;
            const uint32_t format = static_cast<uint32_t>((tagLo >> 58) & 0x3u);
            uint32_t nreg = static_cast<uint32_t>((tagLo >> 60) & 0xFu);
            if (nreg == 0u)
                nreg = 16u;

            uint64_t payload = nloop * 16u; // IMAGE, and the unused format 3 that behaves like it
            if (format == 0u)               // PACKED
                payload = nloop * nreg * 16u;
            else if (format == 1u) // REGLIST, filled up to a quadword
                payload = (nloop * nreg * 8u + 15u) & ~15ull;

            const uint64_t available = sizeBytes - offset - 16u;
            if (payload > available)
            {
                if (format >= kGifFmtImage)
                {
                    extent.missingImage = static_cast<uint32_t>((payload - available) / 16u);
                    extent.completeBytes = sizeBytes;
                }
                return extent;
            }
            offset += 16u + static_cast<uint32_t>(payload);
            extent.completeBytes = offset;
        }
        return extent;
    }

    // After a DIRECT that ended inside an image, the rest of the image normally comes with a DIRECT of its
    // own. Some packets leave that one out. This tells the two apart.
    bool startsWithImageData(const uint8_t *data, uint32_t sizeBytes)
    {
        if (sizeBytes < 16u)
            return false;
        for (uint32_t pos = 0u; pos + 4u <= sizeBytes; pos += 4u)
        {
            uint32_t code = 0u;
            std::memcpy(&code, data + pos, sizeof(code));
            if (code == 0u)
                continue; // NOP
            const uint8_t command = static_cast<uint8_t>(code >> 24) & 0x7Fu;
            if (command == VIF_DIRECT || command == VIF_DIRECTHL)
                return false;
            const bool plain = (code & 0x00FFFFFFu) == 0u;
            return !(plain && (command == VIF_FLUSHE || command == VIF_FLUSH || command == VIF_FLUSHA)) &&
                   !(command == VIF_MSKPATH3 && (code & 0x00FF7FFFu) == 0u) &&
                   !(command == VIF_MARK && (code & 0x00FF0000u) == 0u);
        }
        return false;
    }
}

void PS2Memory::processVIF0Data(uint32_t srcPhys, uint32_t sizeBytes)
{
    if (srcPhys < PS2_RAM_SIZE)
        processVIF0Data(m_rdram + srcPhys, std::min(sizeBytes, PS2_RAM_SIZE - srcPhys));
}

void PS2Memory::processVIF0Data(const uint8_t *data, uint32_t sizeBytes)
{
    processVifData(0u, data, sizeBytes);
}

void PS2Memory::processVIF1Data(uint32_t srcPhys, uint32_t sizeBytes)
{
    if (srcPhys < PS2_RAM_SIZE)
        processVIF1Data(m_rdram + srcPhys, std::min(sizeBytes, PS2_RAM_SIZE - srcPhys));
}

void PS2Memory::processVIF1Data(const uint8_t *data, uint32_t sizeBytes)
{
    processVifData(1u, data, sizeBytes);
}

void PS2Memory::processVifData(uint32_t unit, const uint8_t *data, uint32_t sizeBytes)
{
    VifWork &work = m_vifWork[unit];
    if (sizeBytes != 0u && work.held.size() + sizeBytes > kMaxHeldBytes)
        return;

    // Data that was left over from earlier comes first.
    std::vector<uint8_t> joined;
    if (!work.held.empty())
    {
        joined.swap(work.held);
        joined.insert(joined.end(), data, data + sizeBytes);
        data = joined.data();
        sizeBytes = static_cast<uint32_t>(joined.size());
    }

    const uint32_t used = runVif(unit, data, sizeBytes);
    if (used < sizeBytes)
        work.held.assign(data + used, data + sizeBytes);

    VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;
    regs.stat &= ~kStatPhase;
    if ((regs.stat & kStatStall) != 0u)
        regs.stat |= kStatPhaseDecode;
    else if (work.busy)
        regs.stat |= kStatPhaseData;
}

uint32_t PS2Memory::runVif(uint32_t unit, const uint8_t *data, uint32_t sizeBytes)
{
    VifWork &work = m_vifWork[unit];
    VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;

    uint32_t pos = 0u;
    while ((regs.stat & kStatStall) == 0u)
    {
        if (!work.busy)
        {
            if (unit == 1u && m_gifStreams[0].missingImage != 0u && startsWithImageData(data + pos, sizeBytes - pos))
            {
                const uint32_t bytes = std::min(m_gifStreams[0].missingImage, (sizeBytes - pos) / 16u) * 16u;
                submitGifPacket(GifPathId::Path2, data + pos, bytes, true, work.directHl);
                pos += bytes;
                continue;
            }
            if (sizeBytes - pos < 4u)
                break;
            std::memcpy(&regs.code, data + pos, sizeof(regs.code));
            pos += 4u;
            startVifCode(unit);
        }

        if (work.busy && !continueVifCode(unit, data, sizeBytes, pos))
            break; // the rest of its data comes later
        work.busy = false;

        if ((regs.code & 0x80000000u) != 0u && (regs.err & kErrMaskIrq) == 0u)
        {
            regs.stat |= kStatIrq;
            // The VIF waits for the game after every VIFcode with an interrupt except MARK.
            if (((regs.code >> 24) & 0x7Fu) != VIF_MARK)
                regs.stat |= kStatIrqStall;
            raiseIntc(4u + unit);
        }
        if (work.stopRequested)
        {
            work.stopRequested = false;
            regs.stat |= kStatStopped;
        }
    }
    return pos;
}

// Does what a VIFcode does at once. One that needs data leaves `busy` set.
void PS2Memory::startVifCode(uint32_t unit)
{
    VifWork &work = m_vifWork[unit];
    VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;
    const uint8_t command = static_cast<uint8_t>((regs.code >> 24) & 0x7Fu);
    const uint32_t imm = regs.code & 0xFFFFu;
    const uint32_t num = (regs.code >> 16) & 0xFFu;

    auto needsData = [&work](uint32_t count, uint32_t address)
    {
        work.busy = true;
        work.left = count;
        work.address = address;
        work.cycle = 0u;
        work.dataBytes = 0u;
    };

    if ((command & 0x60u) == 0x60u) // UNPACK
    {
        uint32_t address = imm & 0x3FFu;
        if (unit == 1u && (imm & 0x8000u) != 0u)
            address += regs.tops;
        needsData(num == 0u ? 256u : num, address);
        regs.num = unit == 0u ? num : work.left;
        return;
    }

    switch (command)
    {
    case VIF_STCYCL:
        regs.cycle = imm;
        break;
    case VIF_ITOP:
        regs.itops = imm & 0x3FFu;
        break;
    case VIF_STMOD:
        regs.mode = imm & 3u;
        break;
    case VIF_MARK:
        regs.mark = imm;
        regs.stat |= kStatMark;
        break;
    case VIF_STMASK:
        needsData(1u, 0u);
        break;
    case VIF_STROW:
    case VIF_STCOL:
        needsData(4u, 0u);
        break;
    case VIF_MPG:
        needsData(num == 0u ? 256u : num, imm * 8u);
        regs.num = unit == 0u ? num : work.left;
        break;
    case VIF_MSCAL:
    case VIF_MSCALF:
    case VIF_MSCNT:
        startVifProgram(unit, command == VIF_MSCNT, imm * 8u);
        break;
    default:
        break;
    }
    if (unit == 0u)
        return;

    // Only VIF1 has these.
    switch (command)
    {
    case VIF_OFFSET:
        // Starts the double buffer again at its first half. BASE stays as it is.
        regs.ofst = imm & 0x3FFu;
        regs.tops = regs.base & 0x3FFu;
        regs.stat &= ~kStatDoubleBuffer;
        break;
    case VIF_BASE:
        regs.base = imm & 0x3FFu; // TOPS follows at the next OFFSET or MSCAL
        break;
    case VIF_MSKPATH3:
    {
        const bool wasMasked = m_path3Masked;
        m_path3Masked = (imm & 0x8000u) != 0u;
        if (wasMasked && !m_path3Masked)
            flushMaskedPath3Packets();
        break;
    }
    case VIF_DIRECT:
    case VIF_DIRECTHL:
        work.directHl = command == VIF_DIRECTHL;
        needsData(imm == 0u ? 65536u : imm, 0u);
        break;
    default:
        break;
    }
}

void PS2Memory::startVifProgram(uint32_t unit, bool resume, uint32_t startPC)
{
    if (unit == 0u)
    {
        vif0_regs.itop = vif0_regs.itops & 0x3FFu;
        if (m_vu0ProgramCallback)
            m_vu0ProgramCallback(startPC & (PS2_VU0_CODE_SIZE - 1u), vif0_regs.itop, resume);
        return;
    }

    VIFRegisters &regs = vif1_regs;
    const uint32_t top = regs.tops & 0x3FFu;
    const uint32_t itop = regs.itops & 0x3FFu;
    regs.top = top;
    regs.itop = itop;
    // The program works on this half of the double buffer while the VIF fills the other one.
    regs.tops = ((regs.stat & kStatDoubleBuffer) != 0u ? regs.base : regs.base + regs.ofst) & 0x3FFu;
    regs.stat ^= kStatDoubleBuffer;

    if (resume)
    {
        if (m_vu1MscntCallback)
            m_vu1MscntCallback(top, itop);
    }
    else if (m_vu1MscalCallback)
    {
        m_vu1MscalCallback(startPC, top, itop);
    }
}

// Uses the data that is there. Returns true when the VIFcode is finished.
bool PS2Memory::continueVifCode(uint32_t unit, const uint8_t *data, uint32_t sizeBytes, uint32_t &pos)
{
    VifWork &work = m_vifWork[unit];
    VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;
    const uint8_t command = static_cast<uint8_t>((regs.code >> 24) & 0x7Fu);

    if ((command & 0x60u) == 0x60u)
        return unpackVifData(unit, data, sizeBytes, pos);

    switch (command)
    {
    case VIF_STMASK:
    case VIF_STROW:
    case VIF_STCOL:
    {
        uint32_t *target = command == VIF_STMASK ? &regs.mask : (command == VIF_STROW ? regs.row : regs.col);
        while (work.left != 0u && sizeBytes - pos >= 4u)
        {
            std::memcpy(target + work.address, data + pos, 4u);
            pos += 4u;
            ++work.address;
            --work.left;
        }
        break;
    }
    case VIF_MPG:
    {
        const uint32_t count = std::min(work.left, (sizeBytes - pos) / 8u);
        uint8_t *micro = unit == 0u ? m_vu0Code : m_vu1Code;
        const uint32_t microSize = unit == 0u ? PS2_VU0_CODE_SIZE : PS2_VU1_CODE_SIZE;
        if (count != 0u && micro)
        {
            uploadMicroMemory(micro, microSize, work.address & (microSize - 1u), data + pos, count * 8u);
            if (unit == 0u)
                markVU0CodeModified();
            else
                markVU1CodeModified();
        }
        pos += count * 8u;
        work.address += count * 8u;
        work.left -= count;
        regs.num = work.left;
        break;
    }
    case VIF_DIRECT:
    case VIF_DIRECTHL:
    {
        const uint32_t count = std::min(work.left, (sizeBytes - pos) / 16u);
        if (count != 0u)
            submitGifPacket(GifPathId::Path2, data + pos, count * 16u, true, work.directHl);
        pos += count * 16u;
        work.left -= count;
        break;
    }
    default:
        work.left = 0u;
        break;
    }
    return work.left == 0u;
}

bool PS2Memory::unpackVifData(uint32_t unit, const uint8_t *data, uint32_t sizeBytes, uint32_t &pos)
{
    VifWork &work = m_vifWork[unit];
    VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;
    const uint8_t command = static_cast<uint8_t>((regs.code >> 24) & 0x7Fu);
    const bool masked = (command & 0x10u) != 0u;
    const UnpackFormat format = unpackFormat(command, (regs.code & 0x4000u) != 0u);
    const bool colour = format.read == &unpackColour;

    uint8_t *vuData = unit == 0u ? m_vu0Data : m_vu1Data;
    const uint32_t vectorMask = (unit == 0u ? PS2_VU0_DATA_SIZE : PS2_VU1_DATA_SIZE) / 16u - 1u;

    // STCYCL sets blocks of WL written vectors. With CL >= WL the address skips CL - WL vectors after each
    // block. With CL < WL only the first CL vectors of a block have data and the others are filled in.
    const uint32_t cl = regs.cycle & 0xFFu;
    const uint32_t wl = (regs.cycle >> 8) & 0xFFu;
    const uint32_t block = wl == 0u ? 256u : wl;
    const bool filling = cl < block && regs.cycle != 0u;
    const uint32_t skip = filling || regs.cycle == 0u ? 0u : cl - block;

    // Colours have no addition: STMOD does not apply to them.
    const uint32_t mode = colour ? 0u : (regs.mode & 3u);

    if (!vuData)
        work.left = 0u;

    // Most data of a game: whole vectors, one after the other.
    if (!masked && mode == 0u && !filling && skip == 0u && format.bytes == 16u)
    {
        while (work.left != 0u && sizeBytes - pos >= 16u)
        {
            const uint32_t target = work.address & vectorMask;
            const uint32_t count = std::min({work.left, (sizeBytes - pos) / 16u, vectorMask + 1u - target});
            std::memcpy(vuData + target * 16u, data + pos, count * 16u);
            pos += count * 16u;
            work.address += count;
            work.left -= count;
        }
        work.dataBytes = 0u;
    }

    while (work.left != 0u)
    {
        const bool hasData = !filling || work.cycle < cl;
        uint32_t read[4] = {};
        if (hasData)
        {
            if (sizeBytes - pos < format.bytes)
                break;
            // The part after a vector with three parts is lost when that vector ends a quadword.
            const uint32_t end = pos + format.bytes;
            format.read(data + pos, (end & 15u) != 0u && sizeBytes - end >= format.partBytes, read);
            pos = end;
            work.dataBytes += format.bytes;
        }

        uint32_t lanes[4];
        uint8_t *target = vuData + (work.address & vectorMask) * 16u;
        std::memcpy(lanes, target, sizeof(lanes));
        const uint32_t column = std::min(work.cycle, 3u);
        for (uint32_t field = 0u; field < 4u; ++field)
        {
            uint32_t source = masked ? (regs.mask >> ((column * 4u + field) * 2u)) & 0x3u : 0u;
            if (source == 0u && !hasData)
                source = 1u;

            switch (source)
            {
            case 0u: // data
                if (mode == 1u || mode == 2u)
                    lanes[field] = read[field] + regs.row[field];
                else
                    lanes[field] = read[field];
                if (mode >= 2u)
                    regs.row[field] = lanes[field];
                break;
            case 1u:
                lanes[field] = regs.row[field];
                break;
            case 2u:
                lanes[field] = regs.col[column];
                break;
            default: // write protected
                break;
            }
        }
        std::memcpy(target, lanes, sizeof(lanes));

        ++work.address;
        if (++work.cycle == block)
        {
            work.cycle = 0u;
            work.address += skip;
        }
        --work.left;
    }
    regs.num = unit == 0u ? work.left & 0xFFu : work.left;
    if (work.left != 0u)
        return false;

    // VIFcodes start on whole words.
    const uint32_t padding = (0u - work.dataBytes) & 3u;
    if (sizeBytes - pos < padding)
        return false;
    pos += padding;
    return true;
}

void PS2Memory::resetVif(uint32_t unit)
{
    m_vifWork[unit] = {};
    if (unit == 0u)
    {
        vif0_regs = {};
        return;
    }
    vif1_regs = {};
    m_gifStreams[0] = {};
    if (m_path3Masked)
    {
        m_path3Masked = false;
        flushMaskedPath3Packets();
    }
}

namespace
{
    enum VifRegisterOffset : uint32_t
    {
        VIF_REG_STAT = 0x00,
        VIF_REG_FBRST = 0x10,
        VIF_REG_ERR = 0x20,
        VIF_REG_MARK = 0x30,
        VIF_REG_CYCLE = 0x40,
        VIF_REG_MODE = 0x50,
        VIF_REG_NUM = 0x60,
        VIF_REG_MASK = 0x70,
        VIF_REG_CODE = 0x80,
        VIF_REG_ITOPS = 0x90,
        VIF_REG_BASE = 0xA0,
        VIF_REG_OFST = 0xB0,
        VIF_REG_TOPS = 0xC0,
        VIF_REG_ITOP = 0xD0,
        VIF_REG_TOP = 0xE0,
        VIF_REG_ROW = 0x100,
        VIF_REG_COL = 0x140,
    };
}

void PS2Memory::writeVifRegister(uint32_t unit, uint32_t offset, uint32_t value)
{
    VifWork &work = m_vifWork[unit];
    VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;
    switch (offset)
    {
    case VIF_REG_STAT:
        if (unit == 1u) // FDR, the direction of the FIFO, is the only bit that a program can set
            regs.stat = (regs.stat & ~(1u << 23)) | (value & (1u << 23));
        break;
    case VIF_REG_FBRST:
        if ((value & 0x1u) != 0u) // RST
            resetVif(unit);
        if ((value & 0x2u) != 0u) // FBK
        {
            work = {};
            regs.stat |= kStatBroken;
        }
        if ((value & 0x4u) != 0u) // STP
        {
            if (work.busy)
                work.stopRequested = true;
            else
                regs.stat |= kStatStopped;
        }
        if ((value & 0x8u) != 0u) // STC
        {
            const bool stalled = (regs.stat & kStatStall) != 0u;
            regs.stat &= ~(kStatStall | kStatIrq | kStatErrors);
            if (stalled)
                processVifData(unit, nullptr, 0u);
        }
        break;
    case VIF_REG_ERR:
        regs.err = value & 0x7u;
        break;
    case VIF_REG_MARK:
        regs.mark = value & 0xFFFFu;
        regs.stat &= ~kStatMark;
        break;
    case VIF_REG_CYCLE:
        regs.cycle = value & 0xFFFFu;
        break;
    case VIF_REG_MODE:
        regs.mode = value & 0x3u;
        break;
    case VIF_REG_NUM:
        regs.num = value & 0xFFu;
        break;
    case VIF_REG_MASK:
        regs.mask = value;
        break;
    case VIF_REG_CODE:
        if (!work.busy)
            regs.code = value;
        break;
    case VIF_REG_ITOPS:
        regs.itops = value & 0x3FFu;
        break;
    case VIF_REG_BASE:
        regs.base = value & 0x3FFu;
        break;
    case VIF_REG_OFST:
        regs.ofst = value & 0x3FFu;
        break;
    case VIF_REG_TOPS:
        regs.tops = value & 0x3FFu;
        break;
    case VIF_REG_ITOP:
        regs.itop = value & 0x3FFu;
        break;
    case VIF_REG_TOP:
        regs.top = value & 0x3FFu;
        break;
    default:
        if (offset >= VIF_REG_ROW && offset < VIF_REG_ROW + 0x40u && (offset & 0xFu) == 0u)
            regs.row[(offset - VIF_REG_ROW) >> 4] = value;
        else if (offset >= VIF_REG_COL && offset < VIF_REG_COL + 0x40u && (offset & 0xFu) == 0u)
            regs.col[(offset - VIF_REG_COL) >> 4] = value;
        break;
    }
}

uint32_t PS2Memory::readVifRegister(uint32_t unit, uint32_t offset) const
{
    const VIFRegisters &regs = unit == 0u ? vif0_regs : vif1_regs;
    switch (offset)
    {
    case VIF_REG_STAT:
        return regs.stat;
    case VIF_REG_ERR:
        return regs.err;
    case VIF_REG_MARK:
        return regs.mark;
    case VIF_REG_CYCLE:
        return regs.cycle;
    case VIF_REG_MODE:
        return regs.mode;
    case VIF_REG_NUM:
        return regs.num;
    case VIF_REG_MASK:
        return regs.mask;
    case VIF_REG_CODE:
        return regs.code;
    case VIF_REG_ITOPS:
        return regs.itops;
    case VIF_REG_BASE:
        return regs.base;
    case VIF_REG_OFST:
        return regs.ofst;
    case VIF_REG_TOPS:
        return regs.tops;
    case VIF_REG_ITOP:
        return regs.itop;
    case VIF_REG_TOP:
        return regs.top;
    default:
        if (offset >= VIF_REG_ROW && offset < VIF_REG_ROW + 0x40u && (offset & 0xFu) == 0u)
            return regs.row[(offset - VIF_REG_ROW) >> 4];
        if (offset >= VIF_REG_COL && offset < VIF_REG_COL + 0x40u && (offset & 0xFu) == 0u)
            return regs.col[(offset - VIF_REG_COL) >> 4];
        return 0u;
    }
}

// Hands on a GIF packet from VIF1 (path 2) or from the GIF's own DMA channel (path 3). Both can deliver a
// packet in several transfers, so what is not complete yet waits here. Image data does not have to wait:
// each piece goes on with a tag of its own.
void PS2Memory::joinGifPacket(GifPathId pathId, const uint8_t *data, uint32_t sizeBytes, bool path2DirectHl)
{
    GifStream &stream = m_gifStreams[pathId == GifPathId::Path2 ? 0u : 1u];
    sizeBytes &= ~15u;

    if (stream.missingImage != 0u)
    {
        const uint32_t count = std::min(stream.missingImage, sizeBytes / 16u);
        stream.missingImage -= count;
        const uint64_t tag = static_cast<uint64_t>(count) |
                             (stream.missingImage == 0u ? 1ull << 15 : 0ull) |
                             (static_cast<uint64_t>(kGifFmtImage) << 58);
        std::vector<uint8_t> piece(16u + static_cast<size_t>(count) * 16u, 0u);
        std::memcpy(piece.data(), &tag, sizeof(tag));
        std::memcpy(piece.data() + 16u, data, static_cast<size_t>(count) * 16u);
        emitGifPacket(pathId, piece.data(), static_cast<uint32_t>(piece.size()), path2DirectHl);
        data += count * 16u;
        sizeBytes -= count * 16u;
        if (sizeBytes == 0u)
            return;
    }

    std::vector<uint8_t> joined;
    if (!stream.rest.empty())
    {
        joined.swap(stream.rest);
        joined.insert(joined.end(), data, data + sizeBytes);
        data = joined.data();
        sizeBytes = static_cast<uint32_t>(joined.size());
    }

    const GifExtent extent = measureGifPacket(data, sizeBytes);
    if (extent.completeBytes != 0u)
        emitGifPacket(pathId, data, extent.completeBytes, path2DirectHl);
    stream.missingImage = extent.missingImage;
    stream.rest.assign(data + extent.completeBytes, data + sizeBytes);
}
