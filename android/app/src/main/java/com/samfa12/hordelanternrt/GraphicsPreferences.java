package com.samfa12.hordelanternrt;

import android.content.SharedPreferences;

/** Thin graphics-only storage adapter. GPU application belongs to the shared native owner. */
final class GraphicsPreferences {
    static final String TEMPORAL = "temporalUpscaling";
    static boolean temporalForLaunch(SharedPreferences preferences, android.content.Intent intent,
                                     boolean allowDebugOverride) {
        final boolean saved = preferences.getBoolean(TEMPORAL, false);
        return allowDebugOverride && intent != null
                ? intent.getBooleanExtra("horde.debug.temporal", saved) : saved;
    }
    static final String PENDING = "graphics_pending";
    static final String FIRE = "fire_detail";
    static final String CAP = "graphics_preview_cap";
    static final String GLASS = "graphics_glass_enabled";
    static final String PENDING_GLASS = "graphics_pending_glass";
    static final String SHADOW = "graphics_shadow_quality";
    static final String PENDING_SHADOW = "graphics_pending_shadow";
    // Value 0 was the removed, broken Lower setting. It is translated while
    // reading old records and is never a valid live choice.
    private static final int LEGACY_SHADOW_LOWER = 0;
    static final int SHADOW_CURRENT = 1, SHADOW_HIGHER = 2;
    static final int FIRE_MOBILE = 0, FIRE_HIGH = 1, FIRE_LOW = 2;
    static final int SCHEMA = 5;
    static final String MIST = "graphics_mist_enabled";
    static final String PENDING_MIST = "graphics_pending_mist";
    static final String DUST = "graphics_dust_quality";
    static final String PENDING_DUST = "graphics_pending_dust";
    static final String UNSTORED_MOBILE_DEFAULTS = "graphics_unstored_mobile_defaults";
    static final int MIN_RENDER_SCALE_PERCENT = BuildConfig.MIN_RENDER_SCALE_PERCENT;
    static boolean validScale(int scale, int minimum) {
        return (minimum == 25 && scale >= 25 && scale <= 100) || (minimum == 50 || minimum == 33) && ((scale >= 50 && scale <= 100) ||
                (minimum == 33 && (scale == 33 || scale == 40)));
    }
    static final class Values {
        final int scale, water, fire, cap, shadow, dust;
        final boolean glassEnabled, mistEnabled;
        Values(int scale, int water, int fire, int cap) {
            this(scale, water, fire, cap, true);
        }
        Values(int scale, int water, int fire, int cap, boolean glassEnabled) {
            this(scale, water, fire, cap, glassEnabled, SHADOW_CURRENT);
        }
        Values(int scale, int water, int fire, int cap, boolean glassEnabled, int shadow) {
            this(scale, water, fire, cap, glassEnabled, shadow, true);
        }
        Values(int scale, int water, int fire, int cap, boolean glassEnabled, int shadow, boolean mistEnabled) {
            this(scale, water, fire, cap, glassEnabled, shadow, mistEnabled, 0);
        }
        Values(int scale, int water, int fire, int cap, boolean glassEnabled, int shadow, boolean mistEnabled, int dust) {
            this.scale = scale; this.water = water; this.fire = fire; this.cap = cap;
            this.glassEnabled = glassEnabled; this.shadow = shadow; this.mistEnabled = mistEnabled; this.dust = dust;
        }
        boolean valid() { return valid(MIN_RENDER_SCALE_PERCENT); }
        boolean valid(int minimum) { return validScale(scale, minimum) && water >= 0 && water <= 2 &&
                fire >= FIRE_MOBILE && fire <= FIRE_LOW && cap >= 15 && cap <= 60 &&
                shadow >= SHADOW_CURRENT && shadow <= SHADOW_HIGHER && dust >= 0 && dust <= 2; }
        boolean same(Values other) { return other != null && scale == other.scale && water == other.water &&
                fire == other.fire && cap == other.cap && glassEnabled == other.glassEnabled &&
                shadow == other.shadow && mistEnabled == other.mistEnabled && dust == other.dust; }
    }
    static Values baseline() { return new Values(75, 1, 0, 30); }
    // Historical accepted appearance remains separate from the mobile startup/reset policy.
    static Values mobileDefaults() { return mobileDefaults(MIN_RENDER_SCALE_PERCENT); }
    static Values mobileDefaults(int minimum) { return new Values(minimum <= 33 ? 33 : 50, 1, FIRE_MOBILE, 30, false, SHADOW_CURRENT, false, 1); }
    static boolean hasGraphicsSettings(SharedPreferences prefs) {
        for (String key : prefs.getAll().keySet()) {
            if (key.equals("render_scale") || key.equals("water_quality") || key.equals(FIRE) ||
                    key.startsWith("graphics_")) return true;
        }
        return false;
    }
    private static boolean usesUnstoredMobileDefaults(SharedPreferences prefs) {
        for (String key : new String[]{"render_scale", "water_quality", FIRE, CAP, GLASS, SHADOW, MIST, DUST, "graphics_schema"}) {
            if (prefs.contains(key)) return false;
        }
        // Only a transaction that began without graphics keys can retain the new mobile policy.
        // Historical pending-only records keep their original accepted baseline.
        try { return prefs.getBoolean(UNSTORED_MOBILE_DEFAULTS, false) &&
                integer(prefs, "graphics_pending_schema", 0) == SCHEMA; }
        catch (ClassCastException invalid) { return false; }
    }
    static int integer(SharedPreferences prefs, String key, int fallback) {
        try { return prefs.getInt(key, fallback); } catch (ClassCastException invalid) { return fallback; }
    }
    static boolean hasPending(SharedPreferences prefs) {
        try { return prefs.getBoolean(PENDING, false); } catch (ClassCastException invalid) { return true; }
    }
    static Values confirmed(SharedPreferences prefs) {
        return confirmed(prefs, MIN_RENDER_SCALE_PERCENT);
    }
    static Values confirmed(SharedPreferences prefs, int minimum) {
        if (!hasGraphicsSettings(prefs) || usesUnstoredMobileDefaults(prefs)) return mobileDefaults(minimum);
        final int schema = integer(prefs, "graphics_schema", prefs.contains("graphics_schema") ? -1 : 1);
        if (schema < 1 || schema > SCHEMA) return baseline();
        final boolean glass;
        try { glass = schema == 1 || prefs.getBoolean(GLASS, true); }
        catch (ClassCastException invalid) { return baseline(); }
        final boolean mist;
        try { mist = schema < 4 || prefs.getBoolean(MIST, true); }
        catch (ClassCastException invalid) { return baseline(); }
        final int dust = schema < 5 ? 0 : integer(prefs, DUST, -1);
        final int water = integer(prefs, "water_quality", 1);
        final int shadow = schema < 3 ? SHADOW_CURRENT : readShadow(prefs, SHADOW, SHADOW_CURRENT);
        final Values values = new Values(integer(prefs, "render_scale", 75), water,
                integer(prefs, FIRE, water == 2 ? 1 : 0), integer(prefs, CAP, 30), glass,
                shadow, mist, dust);
        return values.valid(minimum) && (schema >= 3 || values.fire <= FIRE_HIGH) ? values : baseline();
    }
    static boolean markPending(SharedPreferences prefs, Values candidate) {
        if (!candidate.valid()) return false;
        final boolean unstoredMobileDefaults = !hasGraphicsSettings(prefs) || usesUnstoredMobileDefaults(prefs);
        // Synchronous, bounded local metadata write must complete before native Apply.
        return prefs.edit().putBoolean(UNSTORED_MOBILE_DEFAULTS, unstoredMobileDefaults)
                .putBoolean(PENDING, true).putInt("graphics_pending_scale", candidate.scale)
                .putInt("graphics_pending_water", candidate.water).putInt("graphics_pending_fire", candidate.fire)
                .putInt("graphics_pending_cap", candidate.cap).putBoolean(PENDING_GLASS, candidate.glassEnabled)
                .putInt(PENDING_SHADOW, candidate.shadow).putBoolean(PENDING_MIST, candidate.mistEnabled)
                .putInt(PENDING_DUST, candidate.dust)
                .putInt("graphics_pending_schema", SCHEMA).commit();
    }
    static boolean confirm(SharedPreferences prefs, Values values) {
        if (!values.valid()) return false;
        return prefs.edit().putInt("render_scale", values.scale).putInt("water_quality", values.water)
                .putInt(FIRE, values.fire).putInt(CAP, values.cap).putBoolean(GLASS, values.glassEnabled)
                .putInt(SHADOW, values.shadow).putBoolean(MIST, values.mistEnabled).putInt(DUST, values.dust)
                .putInt("graphics_schema", SCHEMA)
                .putBoolean(UNSTORED_MOBILE_DEFAULTS, false).putBoolean(PENDING, false).commit();
    }
    static boolean clearAfterRestore(SharedPreferences prefs) {
        // Candidate keys remain retained for recovery diagnostics; they never become effective silently.
        final boolean restoreUnstoredMobileDefaults = !hasGraphicsSettings(prefs) || usesUnstoredMobileDefaults(prefs);
        SharedPreferences.Editor editor = prefs.edit().putBoolean(PENDING, false)
                .putBoolean(UNSTORED_MOBILE_DEFAULTS, restoreUnstoredMobileDefaults);
        if (restoreUnstoredMobileDefaults) editor.putInt("graphics_pending_schema", SCHEMA);
        return editor.commit();
    }
    static Values retainedCandidate(SharedPreferences prefs) {
        final int pendingSchema = integer(prefs, "graphics_pending_schema", integer(prefs, "graphics_schema", 1));
        if (pendingSchema < 1 || pendingSchema > SCHEMA) return baseline();
        boolean glass = true;
        if (pendingSchema >= 2) {
            try { glass = prefs.getBoolean(PENDING_GLASS, true); }
            catch (ClassCastException invalid) { return baseline(); }
        }
        final boolean mist;
        try { mist = pendingSchema < 4 || prefs.getBoolean(PENDING_MIST, true); }
        catch (ClassCastException invalid) { return baseline(); }
        final int dust = pendingSchema < 5 ? 0 : integer(prefs, PENDING_DUST, -1);
        final int shadow = pendingSchema < 3 ? SHADOW_CURRENT : readShadow(prefs, PENDING_SHADOW, SHADOW_CURRENT);
        final Values values = new Values(integer(prefs, "graphics_pending_scale", 75), integer(prefs, "graphics_pending_water", 1),
                integer(prefs, "graphics_pending_fire", 0), integer(prefs, "graphics_pending_cap", 30), glass,
                shadow, mist, dust);
        // Retain explicit resolution intent even when recovering in a constrained 50%
        // build. It never becomes effective without owner recovery.
        return values.valid(25) && (pendingSchema >= 3 || values.fire <= FIRE_HIGH) ? values : baseline();
    }
    static boolean presented(long[] snapshot, long generation) {
        return snapshot != null && snapshot.length == 28 && generation > 0 && snapshot[1] == generation &&
                snapshot[13] == 1 && (snapshot[12] == 1 || snapshot[12] == 2) && snapshot[7] > 0 && snapshot[8] > 0 &&
                snapshot[9] > 0 && snapshot[10] > 0 && (snapshot[20] == 0 || snapshot[20] == 1) &&
                (snapshot[21] == 0 || snapshot[21] == 1) &&
                (snapshot[24] == 0 || snapshot[24] == 1) && (snapshot[25] == 0 || snapshot[25] == 1) &&
                snapshot[26] >= 0 && snapshot[26] <= 2 && snapshot[27] >= 0 && snapshot[27] <= 2 &&
                snapshot[5] >= FIRE_MOBILE && snapshot[5] <= FIRE_LOW &&
                snapshot[17] >= FIRE_MOBILE && snapshot[17] <= FIRE_LOW &&
                snapshot[22] >= SHADOW_CURRENT && snapshot[22] <= SHADOW_HIGHER &&
                snapshot[23] >= SHADOW_CURRENT && snapshot[23] <= SHADOW_HIGHER;
    }
    static boolean matchesEffective(long[] snapshot, Values values) {
        return values != null && snapshot != null && snapshot.length == 28 &&
                snapshot[20] == (values.glassEnabled ? 1 : 0) && values.scale == snapshot[3] &&
                values.water == snapshot[4] && values.fire == snapshot[5] && values.cap == snapshot[6] &&
                values.shadow == snapshot[22] && snapshot[24] == (values.mistEnabled ? 1 : 0) && values.dust == snapshot[26];
    }
    static boolean matchesRequested(long[] snapshot, Values values) {
        return values != null && snapshot != null && snapshot.length == 28 &&
                snapshot[21] == (values.glassEnabled ? 1 : 0) && values.scale == snapshot[15] &&
                values.water == snapshot[16] && values.fire == snapshot[17] && values.cap == snapshot[18] &&
                values.shadow == snapshot[23] && snapshot[25] == (values.mistEnabled ? 1 : 0) && values.dust == snapshot[27];
    }
    private static int readShadow(SharedPreferences prefs, String key, int fallback) {
        final int stored = integer(prefs, key, prefs.contains(key) ? -1 : fallback);
        return stored == LEGACY_SHADOW_LOWER ? SHADOW_CURRENT : stored;
    }
    private GraphicsPreferences() {}
}
