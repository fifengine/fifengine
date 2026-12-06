// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_CLASS_H
#define FIFE_CLASS_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cassert>
#include <cstddef>
#include <memory>

// 3rd party library includes

// FIFE includes
namespace FIFE
{

    using fifeid_t = std::size_t;
    /** Base class for all fife classes
     * Used e.g. to track instances over swig conversion
     */
    class FIFE_API FifeClass
    {
        public:
            FifeClass() : m_fifeid(m_curid++), m_lifetimeToken(std::make_shared<int>(0))
            {
            }

            virtual ~FifeClass()
            {
                // Expire any weak observers before the (derived) object finishes dying.
                if (m_lifetimeToken) {
                    m_lifetimeToken.reset();
                }
            }

            /** Gets unique id of this instance inside the engine
             */
            fifeid_t getId() const
            {
                return m_fifeid;
            }

            /** Returns a weak token that expires when this object is destroyed.
             *
             * Callers (engine-side or script-side proxies) can keep a
             * `std::weak_ptr` and check `expired()` before using a non-owning
             * pointer to this object. Generalized from `IPather::lifetimeToken`.
             */
            std::weak_ptr<void> lifetimeToken() const
            {
                return m_lifetimeToken;
            }

            /** True while this object is alive (not destroyed); complements lifetimeToken.
             */
            bool isValid() const
            {
                return m_lifetimeToken != nullptr;
            }

        private:
            fifeid_t m_fifeid;
            std::shared_ptr<void> m_lifetimeToken;
            static inline fifeid_t m_curid = 0;
    };
} // namespace FIFE

#endif
