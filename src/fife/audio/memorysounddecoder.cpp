// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "memorysounddecoder.h"

// Standard C++ library includes
#include <algorithm>
#include <cstddef>

// FIFE includes
#include "util/base/exception.h"

namespace FIFE
{
    MemorySoundDecoder::MemorySoundDecoder(
        std::span<uint8_t const> data, uint64_t sampleRate, bool stereo, bool is8bit) :
        m_data(data.begin(), data.end()), m_size(static_cast<uint64_t>(data.size()))
    {
        if (data.empty()) {
            throw InvalidArgument("MemorySoundDecoder: audio data is empty");
        }
        if (sampleRate == 0) {
            throw InvalidArgument("MemorySoundDecoder: sample rate must be positive");
        }
        m_samplerate = sampleRate;
        m_isstereo   = stereo;
        m_is8bit     = is8bit;
    }

    uint64_t MemorySoundDecoder::getDecodedLength() const
    {
        return m_size;
    }

    bool MemorySoundDecoder::setCursor(uint64_t pos)
    {
        if (pos > m_size) {
            return false;
        }
        m_cursor = pos;
        return true;
    }

    bool MemorySoundDecoder::decode(uint64_t length)
    {
        uint64_t const remaining = m_size - m_cursor;
        m_bufferOffset           = m_cursor;
        m_bufferSize             = std::min(length, remaining);
        m_cursor += m_bufferSize;
        return m_bufferSize == 0;
    }

    void const * MemorySoundDecoder::getBuffer() const
    {
        if (m_bufferOffset >= static_cast<uint64_t>(m_data.size())) {
            return nullptr;
        }
        return &m_data.at(static_cast<std::size_t>(m_bufferOffset));
    }

    uint64_t MemorySoundDecoder::getBufferSize()
    {
        return m_bufferSize;
    }

    void MemorySoundDecoder::releaseBuffer()
    {
    }
} // namespace FIFE
