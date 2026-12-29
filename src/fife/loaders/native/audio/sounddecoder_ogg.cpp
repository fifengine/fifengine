// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "sounddecoder_ogg.h"

// Standard C++ library includes
#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>

// Platform specific includes

// 3rd party library includes

// FIFE includes
#include "util/base/exception.h"
#include "util/log/logger.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_AUDIO);
            return log;
        }

        /* OggVorbis Callback functions
         */
        size_t read(void* ptr, size_t size, size_t nmemb, void* datasource)
        {
            auto* rdp            = static_cast<RawData*>(datasource);
            size_t const restlen = rdp->getDataLength() - rdp->getCurrentIndex();
            size_t const len     = (restlen <= size * nmemb) ? restlen : size * nmemb;
            if (len != 0U) {
                rdp->readInto(static_cast<uint8_t*>(ptr), len);
            }
            return len;
        }

        int seek(void* datasource, ogg_int64_t offset, int whence)
        {
            auto* rdp                 = static_cast<RawData*>(datasource);
            int64_t const data_length = static_cast<int64_t>(rdp->getDataLength());

            switch (whence) {
            case SEEK_SET: {
                if (offset < 0 || offset >= data_length) {
                    return -1;
                }
                rdp->setIndex(static_cast<uint32_t>(offset));
                return 0;
            }
            case SEEK_CUR:
                if (offset < static_cast<ogg_int64_t>(std::numeric_limits<int32_t>::min()) ||
                    offset > static_cast<ogg_int64_t>(std::numeric_limits<int32_t>::max())) {
                    return -1;
                }
                rdp->moveIndex(static_cast<int32_t>(offset));
                return 0;
            case SEEK_END: {
                int64_t const target_index = data_length - 1 + static_cast<int64_t>(offset);
                if (target_index < 0 || target_index >= data_length) {
                    return -1;
                }
                rdp->setIndex(static_cast<uint32_t>(target_index));
                return 0;
            }
            default:
                return -1;
            }
        }

        int close(void* datasource)
        {
            static_cast<void>(datasource);
            return 0;
        }

        // libvorbis declares ov_callbacks::tell_func as `long (*)(void*)`, so long is
        // required by the ABI; NOLINT keeps the lints from demanding a fixed-width type.
        long tell(void* datasource) // NOLINT(runtime/int, google-runtime-int)
        {
            auto* rdp = static_cast<RawData*>(datasource);
            return static_cast<long>((*rdp).getCurrentIndex()); // NOLINT(runtime/int, google-runtime-int)
        }
    } // namespace

    SoundDecoderOgg::SoundDecoderOgg(RawData* rdp) : m_file(rdp), m_ovf{}
    {

        ov_callbacks const ocb = {.read_func = read, .seek_func = seek, .close_func = close, .tell_func = tell};

        if (0 > ov_open_callbacks(m_file.get(), &m_ovf, nullptr, 0, ocb)) {
            throw InvalidFormat("Error opening OggVorbis file");
        }

        vorbis_info const * vi = ov_info(&m_ovf, -1);
        if (vi == nullptr) {
            throw InvalidFormat("Error fetching OggVorbis info");
        }

        if (ov_seekable(&m_ovf) == 0) {
            throw InvalidFormat("OggVorbis file has to be seekable");
        }

        if (vi->rate < 0) {
            throw InvalidFormat("Invalid negative OggVorbis sample rate");
        }

        m_isstereo                  = vi->channels == 2;
        m_samplerate                = static_cast<uint64_t>(vi->rate);
        m_is8bit                    = false;
        ogg_int64_t const pcm_total = ov_pcm_total(&m_ovf, -1);
        if (pcm_total < 0) {
            throw InvalidFormat("Error fetching decoded OggVorbis length");
        }

        m_declength = (m_isstereo ? 2ULL : 1ULL) * 2ULL * static_cast<uint64_t>(pcm_total);
        m_datasize  = 0;
        m_data      = nullptr;
    }

    SoundDecoderOgg::~SoundDecoderOgg()
    {
        m_data.reset();
        ov_clear(&m_ovf);
    }

    bool SoundDecoderOgg::decode(uint64_t length)
    {
        int32_t stream = 0;
        int64_t ret    = 0;

        // release buffer and allocate new memory
        releaseBuffer();
        // The decode length is only known at run time, so std::array cannot be used here.
        m_data = std::make_unique<char[]>(length); // NOLINT(cppcoreguidelines-avoid-c-arrays, modernize-avoid-c-arrays)

        // decode the stream
        m_datasize = 0;

        auto const buf = std::span(m_data.get(), static_cast<size_t>(length));
        while (length - m_datasize > 0) {
            uint64_t const remaining_bytes = length - m_datasize;
            int const chunk_size           = static_cast<int>(
                std::min<uint64_t>(remaining_bytes, static_cast<uint64_t>(std::numeric_limits<int>::max())));

            auto chunk = buf.subspan(static_cast<size_t>(m_datasize));
            ret        = ov_read(&m_ovf, chunk.data(), chunk_size, 0, 2, 1, &stream);
            if (ret > 0) {
                m_datasize += static_cast<uint64_t>(ret);
            } else if (ret == OV_HOLE) {
                continue;
            } else if (ret == 0 || ret <= OV_EREAD) {
                break;
            }
        }

        (void)ret;
        return m_datasize == 0;
    }

    bool SoundDecoderOgg::setCursor(uint64_t pos)
    {
        uint64_t const sample_position = pos / ((m_isstereo ? 2ULL : 1ULL) * 2ULL);
        if (sample_position > static_cast<uint64_t>(std::numeric_limits<ogg_int64_t>::max())) {
            return false;
        }

        return ov_pcm_seek(&m_ovf, static_cast<ogg_int64_t>(sample_position)) == 0;
    }

    void SoundDecoderOgg::releaseBuffer()
    {
        m_data.reset();
    }
} // namespace FIFE
