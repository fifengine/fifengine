// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "rawdata.h"

// Standard C++ library includes
#include <algorithm>
#include <cassert>
#include <format>
#include <limits>
#include <string>
#include <vector>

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
            static Logger log(LM_VFS);
            return log;
        }
    } // namespace

    RawData::RawData(RawDataSource* datasource) : m_datasource(datasource), m_index_current(0)
    {
    }

    RawData::~RawData()
    {
        delete m_datasource;
    }

    std::vector<uint8_t> RawData::getDataInBytes()
    {
        // get the total file size
        uint32_t const size = getDataLength();

        // create output vector
        std::vector<uint8_t> target;

        // resize vector to file size
        target.resize(size);

        // read bytes directly into vector
        readInto(target.data(), target.size());

        return target;
    }

    std::vector<std::string> RawData::getDataInLines()
    {
        std::vector<std::string> target;

        std::string line;
        while (getLine(line)) {
            target.push_back(line);
        }
        return target;
    }

    uint32_t RawData::getDataLength() const
    {
        size_t const dataLength = m_datasource->getSize();
        if (dataLength > std::numeric_limits<uint32_t>::max()) {
            throw Exception("RawData: data length does not fit into uint32_t");
        }
        return static_cast<uint32_t>(dataLength);
    }

    uint32_t RawData::getCurrentIndex() const
    {
        return m_index_current;
    }

    void RawData::setIndex(uint32_t index)
    {
        if (index > getDataLength()) {
            throw IndexOverflow(__FUNCTION__);
        }

        m_index_current = index;
    }

    void RawData::moveIndex(int32_t offset)
    {
        setIndex(static_cast<uint32_t>(static_cast<int64_t>(getCurrentIndex()) + offset));
    }

    void RawData::readInto(uint8_t* buffer, size_t len)
    {
        assert(len <= std::numeric_limits<uint32_t>::max());
        uint32_t const checkedLen = static_cast<uint32_t>(len);

        if (m_index_current + checkedLen > getDataLength()) {
            FL_LOG(_log(), std::format("RawData{} : {} : {}", m_index_current, checkedLen, getDataLength()));
            throw IndexOverflow(__FUNCTION__);
        }

        m_datasource->readInto(buffer, m_index_current, checkedLen);
        m_index_current += checkedLen;
    }

    uint8_t RawData::read8()
    {
        return readSingle<uint8_t>();
    }

    uint16_t RawData::read16Little()
    {
        auto val = readSingle<uint16_t>();
        return littleToHost(val);
    }

    uint32_t RawData::read32Little()
    {
        auto val = readSingle<uint32_t>();
        return littleToHost(val);
    }

    uint16_t RawData::read16Big()
    {
        auto val = readSingle<uint16_t>();
        return bigToHost(val);
    }

    uint32_t RawData::read32Big()
    {
        auto val = readSingle<uint32_t>();
        return bigToHost(val);
    }

    std::string RawData::readString(size_t len)
    {
        std::vector<uint8_t> strVector;
        strVector.resize(len);
        readInto(strVector.data(), len);

        std::string ret(strVector.begin(), strVector.end());

        return ret;
    }

    void RawData::read(std::string& outbuffer, int32_t size)
    {
        if ((size < 0) || ((static_cast<int64_t>(size) + static_cast<int64_t>(m_index_current)) >
                           static_cast<int64_t>(getDataLength()))) {
            int32_t const remaining = static_cast<int32_t>(getDataLength() - m_index_current);
            size                    = remaining;
        }
        if (size == 0) {
            outbuffer = "";
            return;
        }

        outbuffer.resize(static_cast<size_t>(size));

        // read directly into string: std::string is char-based, readInto consumes raw bytes
        auto* const bytes =
            reinterpret_cast<uint8_t*>(outbuffer.data()); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        readInto(bytes, static_cast<size_t>(size));
    }

    bool RawData::getLine(std::string& buffer)
    {
        if (getCurrentIndex() >= getDataLength()) {
            return false;
        }

        buffer = "";
        char c = 0;
        while (getCurrentIndex() < getDataLength() && (c = static_cast<char>(read8())) != '\n') {
            buffer += c;
        }

        return true;
    }

    bool RawData::littleEndian()
    {
        static int32_t endian = 2;
        if (endian == 2) {
            uint32_t value    = 0x01;
            uint8_t firstByte = 0;
            std::memcpy(&firstByte, &value, sizeof(firstByte));
            endian = static_cast<int32_t>(firstByte);
            FL_LOG(
                _log(), std::format("RawDatawe are on a {} machine", (endian == 1 ? "little endian" : "big endian")));
        }

        return endian == 1;
    }

} // namespace FIFE
