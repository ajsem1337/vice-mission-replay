//! Mission & Moments Replay (bwcon/vice-mission-replay, GPL-3.0) as a native PengVIn mod. The mod is upstream's
//! C++; `port/host.cpp` is the host it runs on.

use std::panic::{AssertUnwindSafe, catch_unwind};

use pengvin_mod::actions::{ActionId, KeyChord};
use pengvin_mod::input::{Pad, VK_F5};
use pengvin_mod::overlay::Overlay;
use pengvin_mod::{Host, HostApi, NativeMod, declare_mod};

unsafe extern "C" {
    fn mr_init(host: *const HostApi) -> bool;
    fn mr_tick(player_ready: bool);
    fn mr_overlay(surface: *const Overlay);
    fn mr_key(vk: u8, down: bool, repeats: u16) -> bool;
    fn mr_toggle();
    fn mr_pad(slot: u32, connected: bool, pad: *mut Pad) -> u32;
    fn mr_shutdown();
}

struct MissionReplay;

impl NativeMod for MissionReplay {
    const HAS_OVERLAY: bool = true;
    const HAS_KEY_LISTENER: bool = true;
    const HAS_GAMEPAD_LISTENER: bool = true;

    fn init(host: Host) -> Result<Self, String> {
        // SAFETY: the host table outlives the mod.
        unsafe { mr_init(host.raw()) }
            .then_some(Self)
            .ok_or_else(|| "Mission Replay did not start: see its replay.log".to_owned())
    }

    fn register(&self, host: Host) -> Result<(), String> {
        let _ = host
            .actions()
            .action("toggle_menu", "Mission & Moments Replay")
            .description(
                "Opens or closes the replay menu. The controller buttons are in MissionReplay.ini.",
            )
            .default_key(KeyChord::key(VK_F5))
            .consume(false)
            .on_trigger(on_toggle, 0);
        Ok(())
    }

    fn tick(&self, _frame: u32, _dt: f64, player_ready: bool) {
        unsafe { mr_tick(player_ready) };
    }

    fn overlay(&self, surface: &Overlay) {
        unsafe { mr_overlay(surface) };
    }

    fn on_key(&self, vk: u8, down: bool, repeats: u16, _modifiers: u8) -> bool {
        unsafe { mr_key(vk, down, repeats) }
    }

    fn on_gamepad(&self, slot: u32, connected: bool, pad: &mut Pad) -> u32 {
        unsafe { mr_pad(slot, connected, pad) }
    }

    fn shutdown(&self) {
        unsafe { mr_shutdown() };
    }
}

unsafe extern "C" fn on_toggle(_user: usize, _id: ActionId) {
    let _ = catch_unwind(AssertUnwindSafe(|| unsafe { mr_toggle() }));
}

declare_mod!(MissionReplay);
