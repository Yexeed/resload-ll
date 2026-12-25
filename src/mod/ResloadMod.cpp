#include "mod/ResloadMod.h"

#include <atomic>
#include <exception>
#include <optional>
#include <string>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/game/MinecraftGame.h"
#include "mc/client/gui/GuiData.h"
#include "mc/resources/ResourcePackManager.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"

namespace resload {
namespace {

enum Request : unsigned {
    kNothing      = 0,
    kEverything   = 1u << 0,
    kUiOnly       = 1u << 1,
    kGeometryOnly = 1u << 2,
};

constexpr int kKeyF3 = 0x72;
constexpr int kKeyT  = 0x54;
constexpr int kKeyU  = 0x55;
constexpr int kKeyM  = 0x4D;

std::atomic<unsigned> gReloadRequested{kNothing};
std::atomic<bool>     gF3Down{false};
std::atomic<bool>     gTDown{false};
std::atomic<bool>     gUDown{false};
std::atomic<bool>     gMDown{false};

void resetKeyState() {
    gF3Down.store(false, std::memory_order_relaxed);
    gTDown.store(false, std::memory_order_relaxed);
    gUDown.store(false, std::memory_order_relaxed);
    gMDown.store(false, std::memory_order_relaxed);
}

void requestReload(unsigned what) {
    gReloadRequested.fetch_or(what, std::memory_order_release);
}

void showFeedback(std::string const& message) {
    ResloadMod::getInstance().getSelf().getLogger().info("{}", message);
    try {
        if (auto client = ll::service::getClientInstance(); client && client->getLocalPlayer()) {
            auto gui = client->getGuiData();
            gui->setActionBarMessage(message, std::nullopt);
        }
    } catch (...) {}
}

void doReload(MinecraftGame& game, unsigned request) {
    auto& logger = ResloadMod::getInstance().getSelf().getLogger();
    try {
        if (request & kEverything) {
            showFeedback("[resload] Reloading resources & UI...");
            auto& manager = game.getResourcePackManager();
            game.onActiveResourcePacksChanged(manager);
            game.handleReloadUIDefinitions();
        } else if (request & kUiOnly) {
            showFeedback("[resload] Reloading UI...");
            game.handleReloadUIDefinitions();
        }
        if (request & kGeometryOnly) {
            showFeedback("[resload] Reloading geometry & animation...");
            game.reloadAnimationAndGeometryData(true);
        }
    } catch (std::exception const& e) {
        logger.error("Reload failed: {}", e.what());
    } catch (...) {
        logger.error("Reload failed with unknown exception");
    }
}

void registerCommands() {
    auto& cmd = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand(
        "resload",
        "Hot-reload active resource packs",
        CommandPermissionLevel::Any
    );

    cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) {
        requestReload(kEverything);
        output.success("[resload] Queued full resource reload");
    });

    cmd.overload().text("all").execute([](CommandOrigin const&, CommandOutput& output) {
        requestReload(kEverything);
        output.success("[resload] Queued full resource reload");
    });

    cmd.overload().text("ui").execute([](CommandOrigin const&, CommandOutput& output) {
        requestReload(kUiOnly);
        output.success("[resload] Queued UI reload");
    });

    cmd.overload().text("geo").execute([](CommandOrigin const&, CommandOutput& output) {
        requestReload(kGeometryOnly);
        output.success("[resload] Queued geometry & animation reload");
    });
}

LL_TYPE_INSTANCE_HOOK(
    MinecraftGameUpdateHook,
    ll::memory::HookPriority::Normal,
    MinecraftGame,
    &MinecraftGame::$update,
    void
) {
    if (unsigned req = gReloadRequested.exchange(kNothing, std::memory_order_acquire)) {
        doReload(*this, req);
    }
    origin();
}

LL_TYPE_INSTANCE_HOOK(
    MinecraftGameFocusLostHook,
    ll::memory::HookPriority::Normal,
    MinecraftGame,
    &MinecraftGame::$onAppFocusLost,
    void
) {
    resetKeyState();
    origin();
}

} // namespace

ResloadMod& ResloadMod::getInstance() {
    static ResloadMod instance;
    return instance;
}

bool ResloadMod::load() {
    getSelf().getLogger().info("resload-ll loaded");
    return true;
}

bool ResloadMod::enable() {
    if (!mHooksInstalled) {
        if (MinecraftGameUpdateHook::hook() != 0) {
            getSelf().getLogger().error("Failed to hook MinecraftGame::update");
            return false;
        }
        MinecraftGameFocusLostHook::hook();
        mHooksInstalled = true;
    }

    auto& bus = ll::event::EventBus::getInstance();

    mKeyListener = bus.emplaceListener<ll::event::input::KeyInputEvent>([](ll::event::input::KeyInputEvent& ev) {
        int const  code = ev.keyCode();
        bool const down = ev.isDown();

        if (code == kKeyF3) {
            gF3Down.store(down, std::memory_order_relaxed);
            return;
        }

        auto handleChordKey = [&](std::atomic<bool>& state, unsigned req) {
            bool const wasDown = state.exchange(down, std::memory_order_relaxed);
            if (down && !wasDown && gF3Down.load(std::memory_order_relaxed)) {
                requestReload(req);
                ev.cancel();
            }
        };

        if (code == kKeyT) {
            handleChordKey(gTDown, kEverything);
        } else if (code == kKeyU) {
            handleChordKey(gUDown, kUiOnly);
        } else if (code == kKeyM) {
            handleChordKey(gMDown, kGeometryOnly);
        }
    });

    mCommandListener = bus.emplaceListener<ll::event::command::ClientCommandRegisterEvent>(
        [](ll::event::command::ClientCommandRegisterEvent&) { registerCommands(); }
    );

    getSelf().getLogger().info("resload-ll enabled (F3+T: all, F3+U: UI, F3+M: geo, or /resload)");
    return true;
}

bool ResloadMod::disable() {
    auto& bus = ll::event::EventBus::getInstance();
    if (mKeyListener) {
        bus.removeListener(mKeyListener);
        mKeyListener = nullptr;
    }
    if (mCommandListener) {
        bus.removeListener(mCommandListener);
        mCommandListener = nullptr;
    }
    if (mHooksInstalled) {
        MinecraftGameUpdateHook::unhook();
        MinecraftGameFocusLostHook::unhook();
        mHooksInstalled = false;
    }
    resetKeyState();
    gReloadRequested.store(kNothing, std::memory_order_relaxed);
    return true;
}

} // namespace resload

LL_REGISTER_MOD(resload::ResloadMod, resload::ResloadMod::getInstance());
