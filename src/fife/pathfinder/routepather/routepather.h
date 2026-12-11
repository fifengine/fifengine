// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_PATHFINDER_ROUTEPATHER
#define FIFE_PATHFINDER_ROUTEPATHER

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <list>
#include <map>
#include <memory>
#include <string>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "model/metamodel/ipather.h"
#include "model/structures/location.h"
#include "routepathersearch.h"
#include "util/structures/priorityqueue.h"

namespace FIFE
{

    class Cell;
    class CellCache;
    class Route;
    class Route;

    class FIFE_API RoutePather : public IPather
    {
        public:
            /** Constructor.
             *
             */
            RoutePather() : m_nextFreeSessionId(0), m_maxTicks(1000)
            {
            }

            RoutePather(RoutePather const &)            = delete;
            RoutePather& operator=(RoutePather const &) = delete;

            ~RoutePather() override;

            /** Creates a route between the start and end location that needs be solved.
             *
             * @param start A const reference to the start location.
             * @param end A const reference to the target location.
             * @param immediate A optional boolean, if true the route bypass the max. ticks limit and solves the path
             * immediately, otherwise false.
             * @param costId A const reference to the string that holds the cost identifier. You can use it optional
             * then this cost id is used instead of the default cost.
             */
            Route* createRoute(
                Location const & start,
                Location const & end,
                bool immediate             = false,
                std::string const & costId = "") override;

            /** Solves the route to create a path.
             *
             * @param route A pointer to the route which should be solved.
             * @param priority The priority to assign to search (high are pushed to the front of the queue). @see
             * PriorityType
             * @param immediate A optional boolean, if true the route bypass the max. ticks limit and solves the path
             * immediately, otherwise false.
             * @return A boolean, if true the route could be solved, otherwise false.
             */
            bool solveRoute(Route* route, int32_t priority = MEDIUM_PRIORITY, bool immediate = false) override;

            /** Follows the path of the route.
             *
             * @param current A const reference to the current location.
             * @param route A pointer to the route which should be followed.
             * @param speed A double which holds the speed.
             * @param nextLocation A reference to the next location returned by the pather.
             * @return A boolean, if true the route could be followed, otherwise false.
             */
            bool followRoute(Location const & current, Route* route, double speed, Location& nextLocation) override;

            /** Updates the route pather.
             *
             * Advances the active search by so many time steps. If the search
             * completes then this function pops it from the active session list and
             * continues updating the next session until it runs out of time.
             * @see setMaxTicks()
             */
            void update() override;

            /** Cancels a session.
             *
             * Cancels a route pather session. Determines if it is an active session
             * or not and acts accordingly.
             *
             * @param sessionId The id of the session to cancel.
             * @return True if the session could be canceled false otherwise.
             */
            bool cancelSession(int32_t sessionId) override;

            /** Sets maximal ticks (update steps) to solve routes. @see update()
             * @param ticks A integer which holds the steps. default is 1000
             */
            void setMaxTicks(int32_t ticks) override;

            /** Returns maximal ticks (update steps) to solve routes. @see update()
             * @return A integer which holds the steps. default is 1000
             */
            int32_t getMaxTicks() override;

            /** Returns name of the pathfinder.
             * @return A string that contains the name of the pathfinder.
             */
            std::string getName() const override;

            /** Attempts to replan a route when a blocker is detected mid-follow.
             *  Compares alternative path cost to original; only accepts if within threshold.
             *  @param route The existing route to replan.
             *  @param currentPos The current position of the instance.
             *  @return true if a better path was found and swapped in.
             */
            bool replanRoute(Route* route, Location const & currentPos);

            /** Early-out check: skip replan if the blocker is at the destination itself.
             *  @param route The route being followed.
             *  @param blockerCell The cell that is blocked.
             *  @return false if replanning would be futile.
             */
            bool shouldAttemptReplan(Route* route, Cell* blockerCell);

        private:
            //! A path is a list with locations. Each location holds the coordinate for one cell.
            using Path = std::list<Location>;
            //! Holds the searches and their priority.
            using SessionQueue = PriorityQueue<RoutePatherSearch*, int32_t>;
            //! Holds the sessions.
            using SessionList = std::list<int32_t>;
            /** Adds a session id to the session map.
             *
             * Stores the given session id in the session map.
             *
             * @param sessionId The session id to store.
             */
            void addSessionId(int32_t sessionId);

            /** Makes a new session id.
             *
             *  @return The new session id.
             */
            int32_t makeSessionId();

            /** Are two locations equivalent from the perspective of pathing (same layer coordinates and layer).
             *
             * @param a A const reference to the first location to check.
             * @param b A const reference to the second location to check.
             * @return A boolean, true if the locations are equal, false otherwise.
             */
            bool locationsEqual(Location const & a, Location const & b);

            /** Advances the route past every node the instance has already passed.
             *
             * Keeps the route from steering an instance backwards when its visual
             * position is ahead of the current path node.
             * @param current The current location of the instance.
             * @param route The route to advance.
             */
            void advancePastCurrentNode(Location const & current, Route* route);

            /** Determines if the given session Id is valid.
             *
             * Searches the session list to determine if a search with the given session id
             * has been registered.
             * @param sessionId The session id to check.
             * @return true if one has, false otherwise.
             */
            bool sessionIdValid(int32_t sessionId);

            /** Removes a session id from the session map.
             *
             * @param sessionId The session id to remove.
             * @return True if the sessionId could be removed, false otherwise.
             */
            bool invalidateSessionId(int32_t sessionId);

            //! A map of currently running sessions (searches).
            SessionQueue m_sessions;

            //! Storage for owned search objects (raw pointers in m_sessions reference these).
            std::map<int32_t, std::unique_ptr<RoutePatherSearch>> m_searchStore;

            //! A list of session ids that have been registered.
            SessionList m_registeredSessionIds;

            //! The next free session id.
            int32_t m_nextFreeSessionId;

            //! The maximum number of ticks allowed.
            int32_t m_maxTicks;
    };
} // namespace FIFE
#endif
