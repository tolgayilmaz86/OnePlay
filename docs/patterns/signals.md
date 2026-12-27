# Signals

An event of an engine object, such as a button's click, a collision, a clip ending or a timer firing, is a [`Core::Signal`](../../OnePlayLib/core/oneplay/core/Signal.h). Code that wants to hear it *connects* to the signal and keeps the `ScopedConnection` it gets back. Signals replace gameplay3d's listener interfaces.

## Why

Listener interfaces made the subscriber register a raw pointer to itself, and remember to unregister before it died:

```cpp
class Menu : public Control::Listener {
    void controlEvent(Control* control, EventType evt) override;
};
button->addListener(this, Control::Listener::CLICK);
// ... and removeListener(this) before Menu dies, or the button calls a dangling pointer.
```

With signals, the subscription is an object owned by the subscriber. It cannot outlive the subscriber, so there is nothing to forget:

```cpp
class Menu {
    void play(Control* button) noexcept;
    Core::ScopedConnection _playClicked;
};
_playClicked = button->onClick.connect<&Menu::play>(*this);   // ends when Menu or the button goes
```

## Connecting

There are three ways to connect. All of them return a `ScopedConnection`.

```cpp
// 1. A member function. Its parameters must match the signal's arguments.
_playClicked = playButton->onClick.connect<&Menu::play>(*this);           // void Menu::play(Control*) noexcept

// 2. A lambda without captures that takes the object first.
_volumeChanged = slider->onValueChanged.connect(*this, [](Menu& menu, Slider* slider) noexcept {
    menu.setVolume(slider->getValue());
});

// 3. A lambda without captures and without an object.
_anyClick = button->onClick.connect([](Control* button) noexcept { Log::Info("{} clicked", button->getId()); });
```

**Why no captures?** A connection stores one `void*` and one function pointer, inside itself. A capturing lambda would need storage of its own, on the heap. Put the state you need in the object you connect with, and pass that object: form 2.

**A wrong signature does not compile.** Connecting `void play(int)` to a `Signal<Control, Control*>` fails at the call, with a "constraint not satisfied" message, not inside the template.

## `ScopedConnection`

- **Keep it as a member of the object the callback calls.** Then the connection ends exactly when that object does.
- **It is `[[nodiscard]]`.** A connection you do not keep is destroyed at once and would never be called, so ignoring one does not compile.
- **It is move-only.** Assigning a new connection to a member first ends the old one.
- **`disconnect()`** ends it early. It is safe while the signal is being emitted, even from inside its own callback.
- **`connected()`** is true while the signal will call it, and becomes false if the emitter is destroyed first.
- **Declare connections after the members their callbacks use.** Members are destroyed in reverse order, so the connections then end before what they use is gone.

```cpp
class Hud {
    UI::FormPtr _form;
    UI::Label* _score{nullptr};
    Core::ScopedConnection _scored;        // after _form and _score
    Core::ScopedConnection _hideMessage;
};
```

## Declaring a signal

A signal is a public member of the class whose event it is:

```cpp
class Goal {
public:
    Core::Signal<Goal, Goal*, int> onScored;   // Owner = Goal; passes the goal and the points

private:
    void ballEntered() noexcept {
        onScored.emit(this, 2);
    }
};
```

- **The first template argument is the owner.** `Signal` makes it a friend, and `emit` is private, so **only the owner can emit**. Anyone can connect. Emitting from elsewhere does not compile.
- **The owner need not be the class that holds the signal.** A collision object's `onCollision()` signal is a `Signal<PhysicsController, ...>`: it lives on the object, but only the physics controller, which detects collisions, can emit it.
- **Friendship is not inherited.** `Slider` derives from `Control`, but cannot emit `Control`'s `onClick`. That is why the value signals are declared on the types that send them, as `Signal<Slider, Slider*> onValueChanged`, and why `button->onValueChanged` does not compile.
- **Pass the sender** as the first argument, by convention, so one function can handle several emitters.
- **Keep yourself alive across `emit` if a callback may release you.** The signal copes with being destroyed mid-emission, but the owner's code after `emit` may still use `this`. A click that closes a form releases the button that was clicked, so `Control::notify` holds a `shared_ptr` to itself until the emission returns.
- **Arguments are passed by value or by `const&`**, and every function the signal calls is `noexcept`.

## What happens during an emission

`emit` calls each connection in the order they were made. Callbacks are allowed to change everything around them:

| A callback may… | What happens |
| --- | --- |
| Disconnect itself | It is not called again; the emission goes on with the next one |
| Disconnect another connection | That one is skipped if it has not been called yet |
| Connect a new one | The new one is first called by the *next* emission, not this one |
| Emit the same signal again | The inner emission runs fully, then the outer one goes on |
| Destroy the emitter | The emission stops safely; connections see `connected()` become false |

Signals are for one thread, the game's.

## How it works inside

This section explains the implementation in [`Signal.h`](../../OnePlayLib/core/oneplay/core/Signal.h) and `Signal.cpp`. You do not need it to use signals.

**The list is intrusive.** A `ScopedConnection` holds its own `_previous` and `_next` pointers. So the subscriber's member *is* the list node, and nothing needs to be allocated. Moving a connection points its neighbours at the new address.

**The function's type is erased.** Connections of every signal have one type, so each stores a `void*` object and a function pointer cast to `void (*)()`. The signal that made the connection casts it back before the call:

```cpp
template <auto Method, typename T>
    requires std::invocable<decltype(Method), T&, Args...>
static Delegate delegate(T& object) noexcept {
    return {/* the address of object, as void* */,
            [](void* target, Args... args) noexcept {
                std::invoke(Method, *static_cast<T*>(target), args...);
            }};
}
```

`Method` is a template argument, not a stored value. So the lambda has no captures, and converts to a plain function pointer. A lambda you pass must be an empty type for the same reason: the signal makes a new one at each call.

**The list may change during a walk.** `emit` puts a small `Detail::Emission` record on the stack, and the signal keeps a chain of the ones in progress. The record holds the next connection to call. Three rules make every case in the table above safe:

1. **Disconnecting** moves any emission that was about to call that connection on to the one after it.
2. **Connecting** stamps the connection with the signal's generation number. Each emission raises the number when it starts, and skips connections that are not older than itself.
3. **Destroying the signal** marks every emission in progress as finished. An emission does not touch the signal after that.

**What it leaves out.** There are no locks, no return values from callbacks, and no priorities beyond the order of a tag. `connectSorted` walks the list to find its place, so adding a timer takes time in proportion to the timers that are due later.

## Cost

- **Nothing is allocated.** Each connection holds its own links: the signal is an intrusive doubly linked list of its connections. A signal is four words, a connection seven.
- **Emitting a signal with no connections** is one pointer check. Transforms emit `onChanged` very often, and most have no subscribers.
- **Connecting and disconnecting** are a few pointer writes.

The heap tests in [`tests/heap/SignalHeapTests.cpp`](../../tests/heap/SignalHeapTests.cpp) check that connecting, emitting and disconnecting allocate nothing.

## For owners: ordered and one-shot events

An owner has a few more tools, all private to it:

- **`connectSorted(tag, delegate)`** keeps connections in the order of a 64-bit tag. The [scheduler](../game-loop.md#timers) tags each timer with its due time; an animation clip tags each `connectAt` event with its time.
- **`emitIf(visit, reverse, once, args...)`** calls only the connections `visit` says to, by their tags: `Call`, `Skip` or `Stop`. It can walk from last to first. With `once`, each connection is disconnected just before it is called, for one-shot events such as timers.
- **`Signal::delegate<&T::method>(object)`** builds the `Delegate` these take, typed by the signal so it cannot be connected to another.

An owner that offers timed events wraps these in a public function, as `AnimationClip::connectAt` and `Game::schedule` do.

## Where the engine's signals are

| Signal | On | Sent when |
| --- | --- | --- |
| `onChanged` | `Math::Transform` (every `Node`), `Renderer::Camera` | The transform or camera changes |
| `onPress`, `onRelease`, `onClick`, `onFocusGained`, `onFocusLost` | `UI::Control` | The control is pressed, released, clicked, focused |
| `onValueChanged` | `Slider`, `CheckBox`, `RadioButton`, `JoystickControl` | The value changes |
| `onTextChanged`, `onActivated` | `TextBox` | The text changes; Enter is pressed |
| `onBegin`, `onEnd`, `connectAt(time, ...)` | `Animations::AnimationClip` | The clip starts, ends, or reaches a time |
| `onCollision()` | `Physics::PhysicsCollisionObject` | It starts or stops touching another object |
| `onStatusChanged` | `Physics::PhysicsController` | The world starts or stops moving |
| `schedule(...)` | `Framework::Game` (its `Scheduler`) | A timer is due |

## Mistakes the compiler catches

Each has a test in [`tests/compile-fail/`](../../tests/compile-fail/):

| Mistake | Test |
| --- | --- |
| Discarding the connection | `DiscardedConnection.cpp` |
| Emitting from outside the owner | `SignalEmitOutsideOwner.cpp` |
| Connecting a function with the wrong parameters | `SignalWrongSignature.cpp` |
| Asking a `Button` for `onValueChanged` | `ValueSignalOnButton.cpp` |

## Mistakes it does not catch

- **A connection kept in a local variable** ends at the end of the scope, so it never fires. Keep it as a member.
- **A connection kept by an object other than the one it calls** can outlive that object. Keep it in the object it calls.
- **Connecting in a constructor of an object that is then moved or copied.** The connection points at the old address. Engine objects are not moved, but your own value types might be. Connect after the object has its final address, such as in `initialize()`.

## Lists that change while walked

Some lists hold objects rather than functions, and still change while they are walked. The AI controller's agents and the form manager's forms are two. They use [`Utils::ReentrantList`](../../OnePlayLib/core/oneplay/utils/ReentrantList.h): during `forEach`, a removed entry is only marked and skipped, and erased when the outermost walk ends; an added entry is not visited by the walks already running.

Use a `Signal` for new events. The AI module still has two listener interfaces, `AIState::Listener` and `AIAgent::Listener`; see [Engine modules](../modules.md#ai).
