// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_MEMORYSOUNDDECODER_H
#define FIFE_MEMORYSOUNDDECODER_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <span>
#include <vector>

// FIFE includes
#include "audio/sounddecoder.h"

namespace FIFE
{
    /** Decodes raw PCM audio that is already in memory.
     *
     * The data is copied, so the caller may release its buffer immediately.
     * Samples are interleaved and little-endian: signed 16-bit or unsigned 8-bit.
     */
    class FIFE_API MemorySoundDecoder : public SoundDecoder
    {
        public:
            MemorySoundDecoder(std::span<uint8_t const> data, uint64_t sampleRate, bool stereo, bool is8bit = false);

            MemorySoundDecoder(MemorySoundDecoder const &)            = delete;
            MemorySoundDecoder& operator=(MemorySoundDecoder const &) = delete;

            ~MemorySoundDecoder() override = default;

            uint64_t getDecodedLength() const override;
            bool setCursor(uint64_t pos) override;
            bool decode(uint64_t length) override;
            void const * getBuffer() const override;
            uint64_t getBufferSize() override;
            void releaseBuffer() override;

        private:
            std::vector<uint8_t> m_data;
            uint64_t m_size{0};
            uint64_t m_cursor{0};
            uint64_t m_bufferOffset{0};
            uint64_t m_bufferSize{0};
    };
} // namespace FIFE

#endif
