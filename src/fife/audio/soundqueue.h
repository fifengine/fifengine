// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_SOUNDQUEUE_H
#define FIFE_SOUNDQUEUE_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// FIFE includes
#include "audio/soundclip.h"

namespace FIFE
{
    /** A sound waiting in a SoundQueue.
     */
    struct FIFE_API QueuedSound
    {
            uint32_t id{0};
            SoundClipPtr clip;
            std::string group;
            int priority{0};
            uint64_t sequence{0};
    };

    /** Priority queue of sounds to be played.
     *
     * Higher priority entries are returned first; entries with equal priority
     * keep FIFO order.
     */
    class FIFE_API SoundQueue
    {
        public:
            /** Enqueues a sound and returns its id.
             *
             * @param id Explicit id to use; 0 allocates the next local id.
             * @throws InvalidArgument if clip is null.
             */
            uint32_t push(SoundClipPtr clip, std::string group, int priority = 0, uint32_t id = 0);

            /** Removes and returns the next sound, or nullopt when empty.
             */
            std::optional<QueuedSound> popNext();

            /** Removes a pending sound by id.
             *
             * @return True if the id was found.
             */
            bool cancel(uint32_t id);

            /** Removes all pending sounds of a group.
             *
             * @return Number of removed entries.
             */
            size_t clear(std::string const & group);

            /** Removes all pending sounds.
             *
             * @return Number of removed entries.
             */
            size_t clearAll();

            bool empty() const;
            size_t size() const;
            bool contains(uint32_t id) const;

        private:
            std::vector<QueuedSound> m_entries;
            uint32_t m_nextId{1};
            uint64_t m_nextSequence{0};
    };
} // namespace FIFE

#endif
