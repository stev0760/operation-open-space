// Owners for handles of any kind: a portable, header-only, move-only template over a traits
// type, and the "maybe owned" holder for a handle that is either the holder's own or another
// object's. No <windows.h>: the Win32 traits and the guards are platform/handles_win32.h
// [DESIGN].
//
// A traits type names the handle and how it ends:
//
//   struct ExampleTraits {
//       using handle_type = ...;                            // copyable, compared with ==
//       static handle_type invalid() noexcept;              // what an empty owner holds
//       static void close(handle_type h) noexcept;          // releases one valid handle
//       static bool is_valid(handle_type h) noexcept;       // optional, see below
//   };
//
// A second invalid value. Some APIs report failure with another value than the one an empty
// owner holds (CreateFileW and FindFirstFileW give INVALID_HANDLE_VALUE, CreateEventW gives
// null). Such traits define is_valid, which says which values are handles; without it a value is
// a handle when it differs from invalid(). An owner keeps the value it was given exactly as it
// was given (get() returns it), never closes a value that is_valid rejects, and tests false for
// it; so a site tests the owner (`if (file)`), not get() against one of the failure values.
#pragma once

#include <type_traits>
#include <utility>

namespace is::platform {

namespace detail {

template <class Traits, class = void>
struct HasIsValid : std::false_type {};
template <class Traits>
struct HasIsValid<Traits, std::void_t<decltype(Traits::is_valid(
                              std::declval<typename Traits::handle_type>()))>> : std::true_type {};

// Whether `h` is a handle the traits would close.
template <class Traits>
bool is_handle(const typename Traits::handle_type& h) noexcept {
    if constexpr (HasIsValid<Traits>::value)
        return Traits::is_valid(h);
    else
        return !(h == Traits::invalid());
}

}  // namespace detail

// Owns one handle from its construction (or reset) on and closes it exactly once: when the
// owner is destroyed, reset or assigned another owner's handle. Never closes a value that is
// not a handle (see above). Move-only; a moved-from owner is empty. No implicit conversion to
// the raw handle, so a release function cannot be handed the owner by mistake; get() lends the
// handle, release() gives it away.
template <class Traits>
class UniqueHandle {
public:
    using traits_type = Traits;
    using handle_type = typename Traits::handle_type;
    static_assert(noexcept(Traits::close(std::declval<handle_type>())),
                  "a traits type's close function is noexcept");
    static_assert(noexcept(Traits::invalid()), "a traits type's invalid() is noexcept");
    static_assert(std::is_nothrow_copy_constructible_v<handle_type> &&
                      std::is_nothrow_copy_assignable_v<handle_type>,
                  "a handle is a value that copies without throwing");

    UniqueHandle() noexcept : handle_(Traits::invalid()) {}
    // Takes `h`, which this owner closes from now on (when it is a handle).
    explicit UniqueHandle(handle_type h) noexcept : handle_(h) {}
    UniqueHandle(UniqueHandle&& other) noexcept : handle_(other.release()) {}
    // Closes the handle held, then takes the other's. Safe as a self-move: release() empties
    // this owner first, so reset() has nothing to close and takes the same handle back.
    UniqueHandle& operator=(UniqueHandle&& other) noexcept {
        reset(other.release());
        return *this;
    }
    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;
    ~UniqueHandle() { reset(); }

    // The handle, lent: the owner still closes it. Do not keep it past the owner's life.
    handle_type get() const noexcept { return handle_; }
    // Whether the owner holds a handle.
    explicit operator bool() const noexcept { return detail::is_handle<Traits>(handle_); }

    // Closes the handle held and takes `h` (empty by default). Taking the handle it already
    // holds keeps it and closes nothing, so that no handle is closed twice.
    void reset(handle_type h = Traits::invalid()) noexcept {
        if (detail::is_handle<Traits>(h) && h == handle_) return;
        const handle_type old = handle_;
        handle_ = h;
        if (detail::is_handle<Traits>(old)) Traits::close(old);
    }
    // Gives the handle away without closing it; the owner is empty afterwards.
    [[nodiscard]] handle_type release() noexcept {
        const handle_type h = handle_;
        handle_ = Traits::invalid();
        return h;
    }

private:
    handle_type handle_{};
};

// A handle that is either owned (closed with this holder) or borrowed (another object's or a
// stock object, never closed here): a pool that mixes created and known handles keeps one per
// entry, and a function that hands its caller a handle the caller may or may not own returns
// one, in place of a raw handle and an "owned" flag. A borrowed handle must outlive the holder.
// Move-only; a moved-from holder is empty.
template <class Traits>
class MaybeOwned {
public:
    using handle_type = typename Traits::handle_type;
    using owner_type = UniqueHandle<Traits>;

    MaybeOwned() noexcept : handle_(Traits::invalid()) {}
    // Takes the owner's handle, which this holder closes. Implicit on purpose, so a function
    // returning a MaybeOwned can `return Owner(Create...(...));`.
    MaybeOwned(owner_type&& owned) noexcept : handle_(owned.get()), owner_(std::move(owned)) {}
    // A handle another object owns, or a stock object: held, never closed.
    static MaybeOwned borrowed(handle_type h) noexcept {
        MaybeOwned m;
        m.handle_ = h;
        return m;
    }
    MaybeOwned(MaybeOwned&& other) noexcept
        : handle_(other.handle_), owner_(std::move(other.owner_)) {
        other.handle_ = Traits::invalid();
    }
    MaybeOwned& operator=(MaybeOwned&& other) noexcept {
        if (this != &other) {
            owner_ = std::move(other.owner_);  // closes the handle this holder owned, if any
            handle_ = other.handle_;
            other.handle_ = Traits::invalid();
        }
        return *this;
    }
    MaybeOwned(const MaybeOwned&) = delete;
    MaybeOwned& operator=(const MaybeOwned&) = delete;
    ~MaybeOwned() = default;

    handle_type get() const noexcept { return handle_; }
    // Whether this holder closes the handle.
    bool owned() const noexcept { return static_cast<bool>(owner_); }
    explicit operator bool() const noexcept { return detail::is_handle<Traits>(handle_); }
    // Closes the handle if it is owned; empty afterwards.
    void reset() noexcept {
        owner_.reset();
        handle_ = Traits::invalid();
    }

private:
    handle_type handle_{};  // the handle in use: owner_'s, or a borrowed one
    owner_type owner_;    // empty for a borrowed handle
};

}  // namespace is::platform
