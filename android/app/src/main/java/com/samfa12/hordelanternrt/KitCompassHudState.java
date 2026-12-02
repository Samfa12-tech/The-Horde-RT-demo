package com.samfa12.hordelanternrt;

/** One atomic native publication: bit 0 owned, bit 1 handoff notice, bits 2..7 frame. */
final class KitCompassHudState {
    final boolean owned;
    final boolean notice;
    final int frame;

    private KitCompassHudState(boolean owned, boolean notice, int frame) {
        this.owned = owned;
        this.notice = notice;
        this.frame = frame;
    }

    static KitCompassHudState decode(int packed) {
        return new KitCompassHudState((packed & 1) != 0,
                (packed & 2) != 0, (packed >>> 2) & 63);
    }

    static boolean visible(KitCompassHudState state, boolean showHud, boolean playing,
            boolean alive) {
        return state != null && state.owned && showHud && playing && alive;
    }
}
