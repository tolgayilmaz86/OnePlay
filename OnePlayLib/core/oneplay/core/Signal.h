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
#pragma once

#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace OnePlay::Core {

    class ScopedConnection;

    namespace Detail {

        /** One emission of a signal in progress, on the stack of the function that emits. */
        struct Emission {
            class SignalBase* signal{nullptr};  // The signal being emitted.
            ScopedConnection* next{nullptr};    // The next connection to call, or nullptr when done.
            std::uint64_t generation{0};        // Connections made after the emission began are skipped.
            bool reverse{false};                // Walk from the last connection to the first.
            bool signalDestroyed{false};        // Set when a callback destroyed the signal.
            Emission* outer{nullptr};           // The emission this one runs inside, if any.
        };

        /**
         * The part of every Signal that does not depend on its arguments: the list of connections,
         * and the emissions in progress. Signal derives from it.
         */
        class SignalBase {
        protected:
            /** An erased function; the Signal that made a connection casts it back to its real type. */
            using Thunk = void (*)();

            SignalBase() noexcept = default;
            SignalBase(const SignalBase&) = delete;
            SignalBase& operator=(const SignalBase&) = delete;
            ~SignalBase();

            /**
             * Makes connection call thunk with object. Unsorted, it goes after every other
             * connection; sorted, after the last connection whose tag is not greater than tag.
             */
            void link(ScopedConnection& connection, void* object, Thunk thunk, std::uint64_t tag, bool sorted) noexcept;

            /** Starts an emission: pushes it, and points it at the first connection to call. */
            void beginEmission(Emission& emission, bool reverse) noexcept;

            // The rest of an emission uses only these static functions, which do not touch the
            // signal once a callback has destroyed it.

            /**
             * Returns the next connection an emission calls, and moves the emission past it; or
             * nullptr when there are no more.
             */
            [[nodiscard]] static ScopedConnection* nextConnection(Emission& emission) noexcept;

            /** Ends an emission. Does not touch the signal if a callback destroyed it. */
            static void endEmission(Emission& emission) noexcept;

            /** Returns true if nothing is connected. */
            [[nodiscard]] bool hasNoConnections() const noexcept {
                return _head == nullptr;
            }

            /** Disconnects every connection. */
            void disconnectAll() noexcept;

            /** Disconnects one connection, from the signal's side. */
            static void disconnect(ScopedConnection& connection) noexcept;

            /** Returns what a connection calls, for Signal to call it. */
            [[nodiscard]] static void* objectOf(const ScopedConnection& connection) noexcept;
            [[nodiscard]] static Thunk thunkOf(const ScopedConnection& connection) noexcept;
            [[nodiscard]] static std::uint64_t tagOf(const ScopedConnection& connection) noexcept;

        private:
            friend class Core::ScopedConnection;

            void unlink(ScopedConnection& connection) noexcept;
            void relink(ScopedConnection& from, ScopedConnection& to) noexcept;

            ScopedConnection* _head{nullptr};
            ScopedConnection* _tail{nullptr};
            Emission* _emissions{nullptr};
            std::uint64_t _generation{0};
        };

    }  // namespace Detail

    /**
     * The subscriber's end of a connection to a Signal. While it lives, the signal calls the
     * function it was made with; when it is destroyed, or disconnect() is called, the signal stops.
     *
     * Keep it as a member of the object the function calls, so the connection ends when that object
     * does. It is move-only, and it holds its links inside itself: connecting never allocates.
     *
     *     class Menu {
     *         Core::ScopedConnection _playClicked;
     *     };
     *     _playClicked = playButton->onClick.connect<&Menu::play>(*this);
     *
     * A connection that is not kept is destroyed at once, so it would never be called; that is why
     * this type is [[nodiscard]], and ignoring one does not compile.
     */
    class [[nodiscard]] ScopedConnection {
    public:
        /** Connected to nothing. */
        ScopedConnection() noexcept = default;

        ScopedConnection(const ScopedConnection&) = delete;
        ScopedConnection& operator=(const ScopedConnection&) = delete;

        /** Takes over another connection, which is left connected to nothing. */
        ScopedConnection(ScopedConnection&& other) noexcept;

        /** Disconnects this connection, then takes over another. */
        ScopedConnection& operator=(ScopedConnection&& other) noexcept;

        /** Disconnects. */
        ~ScopedConnection() {
            disconnect();
        }

        /**
         * Stops the signal from calling this connection. Safe while the signal is being emitted,
         * even from the function this connection calls.
         */
        void disconnect() noexcept;

        /** Returns true while the signal calls this connection; false after either is gone. */
        [[nodiscard]] bool connected() const noexcept {
            return _signal != nullptr;
        }

    private:
        friend class Detail::SignalBase;

        Detail::SignalBase* _signal{nullptr};
        ScopedConnection* _previous{nullptr};
        ScopedConnection* _next{nullptr};
        void* _object{nullptr};
        void (*_thunk)(){nullptr};
        std::uint64_t _tag{0};
        std::uint64_t _generation{0};
    };

    /**
     * A list of functions to call when something happens: an event of an engine object, such as a
     * button's click. Replaces listener interfaces.
     *
     * The object that owns the signal emits it; anyone may connect to it. Each connect returns a
     * ScopedConnection that the subscriber keeps, and the connection ends when either side is
     * destroyed. Nothing is allocated: each connection holds its own links.
     *
     *     // In the emitter:
     *     Core::Signal<Button, Button*> onClick;
     *     onClick.emit(this);
     *
     *     // In a subscriber, which keeps the connection as a member:
     *     _clicked = button->onClick.connect<&Menu::buttonClicked>(*this);          // void buttonClicked(Button*)
     *     _clicked = button->onClick.connect(*this, [](Menu& menu, Button* button) noexcept { ... });
     *
     * Emitting is reentrant. A callback may connect, disconnect (itself or others), emit again, or
     * destroy the emitter; a connection made during an emission is first called by the next one.
     * The signal is for one thread, the game's.
     *
     * @tparam Owner The class that owns the signal, the only one that may emit it.
     * @tparam Args What the signal passes to each function.
     */
    template <typename Owner, typename... Args>
    class Signal : private Detail::SignalBase {
        friend Owner;

        /** The function a connection calls: the object it was connected with, and the arguments. */
        using Call = void (*)(void*, Args...) noexcept;

    public:
        /**
         * What connect takes: a function and the object it is called with, made by one of the
         * delegate functions. It is typed by the signal, so it cannot connect to another one.
         */
        struct Delegate {
            void* object;
            Call call;
        };

        /** Connected to nothing. */
        Signal() noexcept = default;

        /** Disconnects every connection; a connection's subscriber sees connected() become false. */
        ~Signal() = default;

        Signal(const Signal&) = delete;
        Signal& operator=(const Signal&) = delete;

        /**
         * Makes a delegate that calls a member function of an object.
         *
         * @tparam Method The member function, which takes the signal's arguments.
         * @param object The object to call it on; it must outlive the connection.
         */
        template <auto Method, typename T>
            requires std::invocable<decltype(Method), T&, Args...>
        [[nodiscard]] static Delegate delegate(T& object) noexcept {
            return {const_cast<void*>(static_cast<const void*>(std::addressof(object))),
                    [](void* target, Args... args) noexcept {
                        std::invoke(Method, *static_cast<T*>(target), args...);
                    }};
        }

        /**
         * Makes a delegate that calls a function without captures, which takes the object first and
         * then the signal's arguments.
         *
         * @param object The object to pass; it must outlive the connection.
         * @param function A lambda without captures, or another empty function object.
         */
        template <typename T, typename F>
            requires(std::is_empty_v<F> && std::default_initializable<F> && std::invocable<F, T&, Args...>)
        [[nodiscard]] static Delegate delegate(T& object, F function) noexcept {
            static_cast<void>(function);
            return {const_cast<void*>(static_cast<const void*>(std::addressof(object))),
                    [](void* target, Args... args) noexcept {
                        F{}(*static_cast<T*>(target), args...);
                    }};
        }

        /**
         * Makes a delegate that calls a function without captures, with the signal's arguments.
         *
         * @param function A lambda without captures, or another empty function object.
         */
        template <typename F>
            requires(std::is_empty_v<F> && std::default_initializable<F> && std::invocable<F, Args...>)
        [[nodiscard]] static Delegate delegate(F function) noexcept {
            static_cast<void>(function);
            return {nullptr, [](void*, Args... args) noexcept {
                        F{}(args...);
                    }};
        }

        /**
         * Connects a member function of an object. A function whose parameters do not match the
         * signal's arguments does not compile.
         *
         * @tparam Method The member function, which takes the signal's arguments.
         * @param object The object to call it on; it must outlive the connection, which is simplest
         *        when the connection is one of its members.
         * @return The connection; the signal calls the function while it lives.
         */
        template <auto Method, typename T>
            requires std::invocable<decltype(Method), T&, Args...>
        [[nodiscard]] ScopedConnection connect(T& object) noexcept {
            return connect(delegate<Method>(object));
        }

        /**
         * Connects a function without captures that takes the object first, then the signal's
         * arguments.
         *
         * @param object The object to pass; it must outlive the connection.
         * @param function A lambda without captures.
         * @return The connection; the signal calls the function while it lives.
         */
        template <typename T, typename F>
            requires(std::is_empty_v<F> && std::default_initializable<F> && std::invocable<F, T&, Args...>)
        [[nodiscard]] ScopedConnection connect(T& object, F function) noexcept {
            return connect(delegate(object, function));
        }

        /**
         * Connects a function without captures that takes the signal's arguments.
         *
         * @param function A lambda without captures.
         * @return The connection; the signal calls the function while it lives.
         */
        template <typename F>
            requires(std::is_empty_v<F> && std::default_initializable<F> && std::invocable<F, Args...>)
        [[nodiscard]] ScopedConnection connect(F function) noexcept {
            return connect(delegate(function));
        }

        /**
         * Connects a delegate, after every other connection.
         *
         * @param delegate What to call, from one of the delegate functions.
         * @return The connection; the signal calls the delegate while it lives.
         */
        [[nodiscard]] ScopedConnection connect(Delegate delegate) noexcept {
            ScopedConnection connection;
            link(connection, delegate.object, reinterpret_cast<Thunk>(delegate.call), 0, false);
            return connection;
        }

        /** Returns true if nothing is connected. */
        [[nodiscard]] bool empty() const noexcept {
            return hasNoConnections();
        }

    private:
        /** What emitIf does with a connection, by its tag. */
        enum class Visit : std::uint8_t {
            Call,  ///< Call it.
            Skip,  ///< Go on to the next one.
            Stop,  ///< Call no more connections.
        };

        /**
         * Connects a delegate with a tag, among the others in the order of their tags: after the
         * last one whose tag is not greater. For an owner whose events happen at a time, such as an
         * animation clip's.
         */
        [[nodiscard]] ScopedConnection connectSorted(std::uint64_t tag, Delegate delegate) noexcept {
            ScopedConnection connection;
            link(connection, delegate.object, reinterpret_cast<Thunk>(delegate.call), tag, true);
            return connection;
        }

        /** Calls every connection, in the order they were made. */
        void emit(Args... args) noexcept {
            emitIf(
                [](std::uint64_t) noexcept {
                    return Visit::Call;
                },
                false, false, args...);
        }

        /**
         * Calls the connections that visit says to call, by their tags, first to last or, with
         * reverse, last to first. With once, each connection is disconnected just before it is
         * called, so it is called only once: for one-shot events, such as timers.
         */
        template <typename VisitByTag>
        void emitIf(VisitByTag visit, bool reverse, bool once, Args... args) noexcept {
            if (hasNoConnections())
                return;  // Most signals of most objects have no connection; transforms change often.

            Detail::Emission emission;
            beginEmission(emission, reverse);
            while (ScopedConnection* connection = nextConnection(emission)) {
                const Visit action = visit(tagOf(*connection));
                if (action == Visit::Stop)
                    break;
                if (action == Visit::Skip)
                    continue;
                void* const object = objectOf(*connection);
                const Call call = reinterpret_cast<Call>(thunkOf(*connection));
                if (once)
                    disconnect(*connection);
                call(object, args...);
            }
            endEmission(emission);
        }

        using Detail::SignalBase::disconnectAll;
    };

}  // namespace OnePlay::Core
