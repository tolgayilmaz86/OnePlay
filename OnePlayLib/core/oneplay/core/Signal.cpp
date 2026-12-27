/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <oneplay/Base.h>
#include <oneplay/core/Signal.h>

namespace OnePlay::Core {

    //----------------------------------------------------------------------------
    ScopedConnection::ScopedConnection(ScopedConnection&& other) noexcept {
        if (other._signal)
            other._signal->relink(other, *this);
    }

    //----------------------------------------------------------------------------
    ScopedConnection& ScopedConnection::operator=(ScopedConnection&& other) noexcept {
        if (this == &other)
            return *this;

        disconnect();
        if (other._signal)
            other._signal->relink(other, *this);
        return *this;
    }

    //----------------------------------------------------------------------------
    void ScopedConnection::disconnect() noexcept {
        if (_signal)
            _signal->unlink(*this);
    }

}  // namespace OnePlay::Core

namespace OnePlay::Core::Detail {

    //----------------------------------------------------------------------------
    SignalBase::~SignalBase() {
        // A callback destroyed the signal while it was being emitted: those emissions stop, and
        // do not touch the signal again.
        for (Emission* emission = _emissions; emission; emission = emission->outer) {
            emission->next = nullptr;
            emission->signalDestroyed = true;
        }

        for (ScopedConnection* connection = _head; connection;) {
            ScopedConnection* const next = connection->_next;
            connection->_signal = nullptr;
            connection->_previous = nullptr;
            connection->_next = nullptr;
            connection = next;
        }
    }

    //----------------------------------------------------------------------------
    void SignalBase::link(ScopedConnection& connection, void* object, Thunk thunk, std::uint64_t tag,
                          bool sorted) noexcept {
        connection.disconnect();
        connection._signal = this;
        connection._object = object;
        connection._thunk = thunk;
        connection._tag = tag;
        // An emission under way calls only the connections made before it began.
        connection._generation = _generation;

        // After the last connection whose tag is not greater; unsorted, after the last connection.
        ScopedConnection* previous = _tail;
        if (sorted) {
            while (previous && previous->_tag > tag)
                previous = previous->_previous;
        }

        ScopedConnection* const next = previous ? previous->_next : _head;
        connection._previous = previous;
        connection._next = next;
        if (previous)
            previous->_next = &connection;
        else
            _head = &connection;
        if (next)
            next->_previous = &connection;
        else
            _tail = &connection;
    }

    //----------------------------------------------------------------------------
    void SignalBase::unlink(ScopedConnection& connection) noexcept {
        // An emission that would call this connection next goes on to the one after it.
        for (Emission* emission = _emissions; emission; emission = emission->outer) {
            if (emission->next == &connection)
                emission->next = emission->reverse ? connection._previous : connection._next;
        }

        if (connection._previous)
            connection._previous->_next = connection._next;
        else
            _head = connection._next;
        if (connection._next)
            connection._next->_previous = connection._previous;
        else
            _tail = connection._previous;

        connection._signal = nullptr;
        connection._previous = nullptr;
        connection._next = nullptr;
    }

    //----------------------------------------------------------------------------
    void SignalBase::relink(ScopedConnection& from, ScopedConnection& to) noexcept {
        to._signal = this;
        to._previous = from._previous;
        to._next = from._next;
        to._object = from._object;
        to._thunk = from._thunk;
        to._tag = from._tag;
        to._generation = from._generation;

        if (to._previous)
            to._previous->_next = &to;
        else
            _head = &to;
        if (to._next)
            to._next->_previous = &to;
        else
            _tail = &to;

        for (Emission* emission = _emissions; emission; emission = emission->outer) {
            if (emission->next == &from)
                emission->next = &to;
        }

        from._signal = nullptr;
        from._previous = nullptr;
        from._next = nullptr;
    }

    //----------------------------------------------------------------------------
    void SignalBase::disconnectAll() noexcept {
        while (_head)
            unlink(*_head);
    }

    //----------------------------------------------------------------------------
    void SignalBase::disconnect(ScopedConnection& connection) noexcept {
        connection.disconnect();
    }

    //----------------------------------------------------------------------------
    void SignalBase::beginEmission(Emission& emission, bool reverse) noexcept {
        emission.signal = this;
        emission.reverse = reverse;
        emission.next = reverse ? _tail : _head;
        emission.generation = ++_generation;
        emission.outer = _emissions;
        _emissions = &emission;
    }

    //----------------------------------------------------------------------------
    ScopedConnection* SignalBase::nextConnection(Emission& emission) noexcept {
        while (ScopedConnection* connection = emission.next) {
            emission.next = emission.reverse ? connection->_previous : connection->_next;
            // Made during this emission, or during one it runs inside: called from the next one.
            if (connection->_generation < emission.generation)
                return connection;
        }
        return nullptr;
    }

    //----------------------------------------------------------------------------
    void SignalBase::endEmission(Emission& emission) noexcept {
        if (!emission.signalDestroyed)
            emission.signal->_emissions = emission.outer;
    }

    //----------------------------------------------------------------------------
    void* SignalBase::objectOf(const ScopedConnection& connection) noexcept {
        return connection._object;
    }

    //----------------------------------------------------------------------------
    SignalBase::Thunk SignalBase::thunkOf(const ScopedConnection& connection) noexcept {
        return connection._thunk;
    }

    //----------------------------------------------------------------------------
    std::uint64_t SignalBase::tagOf(const ScopedConnection& connection) noexcept {
        return connection._tag;
    }

}  // namespace OnePlay::Core::Detail
