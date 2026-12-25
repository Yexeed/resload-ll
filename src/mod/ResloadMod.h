#pragma once

#include "ll/api/event/ListenerBase.h"
#include "ll/api/mod/NativeMod.h"

namespace resload {

class ResloadMod {
public:
    static ResloadMod& getInstance();

    ResloadMod() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod&  mSelf;
    ll::event::ListenerPtr mKeyListener;
    ll::event::ListenerPtr mCommandListener;
    bool                   mHooksInstalled{false};
};

} // namespace resload
