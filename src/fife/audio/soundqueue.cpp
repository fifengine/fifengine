// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "soundqueue.h"

// Standard C++ library includes
#include <algorithm>
#include <utility>

// FIFE includes
#include "util/base/exception.h"

namespace FIFE
{
    uint32_t SoundQueue::push(SoundClipPtr clip, std::string group, int priority, uint32_t id)
    {
        if (!clip) {
            throw InvalidArgument("SoundQueue::push: sound clip is null");
        }
        if (id == 0) {
            if (m_nextId == 0) {
                m_nextId = 1;
            }
            id = m_nextId++;
        }

        QueuedSound entry;
        entry.id       = id;
        entry.clip     = std::move(clip);
        entry.group    = std::move(group);
        entry.priority = priority;
        entry.sequence = m_nextSequence++;
        m_entries.push_back(std::move(entry));

        return m_entries.back().id;
    }

    std::optional<QueuedSound> SoundQueue::popNext()
    {
        if (m_entries.empty()) {
            return std::nullopt;
        }

        auto const best = std::min_element(
            m_entries.begin(), m_entries.end(), [](QueuedSound const & a, QueuedSound const & b) {
                if (a.priority != b.priority) {
                    return a.priority > b.priority;
                }
                return a.sequence < b.sequence;
            });

        QueuedSound result = std::move(*best);
        m_entries.erase(best);
        return result;
    }

    bool SoundQueue::cancel(uint32_t id)
    {
        size_t const oldSize = m_entries.size();
        std::erase_if(m_entries, [id](QueuedSound const & entry) {
            return entry.id == id;
        });
        return m_entries.size() != oldSize;
    }

    size_t SoundQueue::clear(std::string const & group)
    {
        size_t const oldSize = m_entries.size();
        std::erase_if(m_entries, [&group](QueuedSound const & entry) {
            return entry.group == group;
        });
        return oldSize - m_entries.size();
    }

    size_t SoundQueue::clearAll()
    {
        size_t const count = m_entries.size();
        m_entries.clear();
        return count;
    }

    bool SoundQueue::empty() const
    {
        return m_entries.empty();
    }

    size_t SoundQueue::size() const
    {
        return m_entries.size();
    }

    bool SoundQueue::contains(uint32_t id) const
    {
        return std::ranges::any_of(m_entries, [id](QueuedSound const & entry) {
            return entry.id == id;
        });
    }
} // namespace FIFE
