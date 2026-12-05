package com.samfa12.hordelanternrt;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertTrue;

import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.util.DisplayMetrics;
import android.view.LayoutInflater;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;

import java.util.HashSet;
import java.util.Set;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

@RunWith(RobolectricTestRunner.class)
@Config(sdk = 34)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public final class ContextualControlsLayoutTest {
    @Test
    public void flaskPickupReusesContextActionAndRopeKeepsPriority() {
        assertEquals(R.string.take_flask_upgrade, MainActivity.contextualInteractLabel((1 << 12) | 1));
        assertEquals(R.string.talk_to_kit, MainActivity.contextualInteractLabel((1 << 14) | 1));
        Context app = RuntimeEnvironment.getApplication();
        assertEquals("Talk to Kit", MainActivity.contextualInteractText(app, (1 << 14) | 1));
        assertEquals(app.getString(R.string.talk_to_kit_left), MainActivity.contextualInteractText(app, (1 << 14) | 1 | (1 << 25)));
        assertEquals(app.getString(R.string.talk_to_kit_right), MainActivity.contextualInteractText(app, (1 << 14) | 1 | (2 << 25)));
        assertEquals(app.getString(R.string.talk_to_kit_behind), MainActivity.contextualInteractText(app, (1 << 14) | 1 | (3 << 25)));
        assertEquals("higher priority action remains selected", R.string.open_tavern_door,
                MainActivity.contextualInteractLabel((1 << 14) | 1 | (1 << 22) | (1 << 25)));
        assertEquals(R.string.directions, MainActivity.contextualInteractLabel((1 << 15) | 1));
        assertEquals(R.string.inspect_archive, MainActivity.contextualInteractLabel((1 << 16) | 1));
        assertEquals(R.string.open_lower_stone, MainActivity.contextualInteractLabel((2 << 16) | 1));
        assertEquals(R.string.listen_to_lantern, MainActivity.contextualInteractLabel((3 << 16) | 1));
        assertEquals(R.string.recall_lantern_words, MainActivity.contextualInteractLabel((4 << 16) | 1));
        assertEquals(R.string.take_road_register, MainActivity.contextualInteractLabel((5 << 16) | 1));
        assertEquals(R.string.restore_shrine_binding, MainActivity.contextualInteractLabel((6 << 16) | 1));
        assertEquals(R.string.show_road_mark, MainActivity.contextualInteractLabel((1 << 19) | 1));
        assertEquals(R.string.show_road_register, MainActivity.contextualInteractLabel((2 << 19) | 1));
        assertEquals(R.string.recall_expedition_routes, MainActivity.contextualInteractLabel((3 << 19) | 1));
        assertEquals(R.string.collect_register_reward, MainActivity.contextualInteractLabel((1 << 24) | 1));
        assertEquals(R.string.learn_air_ward, MainActivity.contextualInteractLabel((1 << 24) | (1 << 19) | 1));
        assertEquals(0, MainActivity.contextualInteractLabel((1 << 24) | (1 << 9) | 1));
        assertEquals(R.string.fit_lantern_hinge, MainActivity.contextualInteractLabel((2 << 25) | 1));
        assertEquals(2, MainActivity.lanternFittingPrice((2 << 25) | 1));
        assertEquals(0, MainActivity.contextualInteractLabel((2 << 25) | (1 << 9) | 1));
        assertEquals(R.string.take_flask_upgrade, MainActivity.contextualInteractLabel((1 << 15) | (1 << 12) | 1));
        assertEquals(0, MainActivity.contextualInteractLabel((1 << 15) | (1 << 9) | 1));
        assertEquals(0, MainActivity.contextualInteractLabel((1 << 14) | (1 << 9) | 1));
        assertEquals(0, MainActivity.contextualInteractLabel((1 << 12) | (1 << 9) | 1));
        assertEquals(R.string.open_chest, MainActivity.contextualInteractLabel((2 << 3) | 1));
        assertEquals(R.string.take_lantern, MainActivity.contextualInteractLabel((4 << 3) | 1));
        final int gardenGrate = 1 << 31;
        assertEquals(R.string.talk_through_grate, MainActivity.contextualInteractLabel(gardenGrate | 1));
        assertEquals(0, MainActivity.contextualInteractLabel(gardenGrate | (1 << 9) | 1));
        assertEquals(0, MainActivity.lanternFittingPrice(gardenGrate | 1));
        assertEquals(0, MainActivity.contextualInteractLabel(0));
    }

    @Test
    public void localReadingsUseTheirOwnOptionalActionDetail() {
        final int fingerpost = (1 << 31) | (7 << 25) | 1;
        final int finish = fingerpost | (1 << 28);
        assertEquals(R.string.read_fingerpost, MainActivity.contextualInteractLabel(fingerpost));
        assertEquals("Read fingerpost", MainActivity.contextualInteractText(
                RuntimeEnvironment.getApplication(), fingerpost));
        assertEquals(R.string.finish_reading_fingerpost, MainActivity.contextualInteractLabel(finish));
        assertEquals("Finish reading", MainActivity.contextualInteractText(
                RuntimeEnvironment.getApplication(), finish));
        final int ledger = fingerpost | (1 << 29);
        assertEquals(R.string.read_stock_ledger, MainActivity.contextualInteractLabel(ledger));
        assertEquals(R.string.finish_reading_fingerpost, MainActivity.contextualInteractLabel(ledger | (1 << 28)));
        assertEquals(R.string.ask_kit_about_treasure,
                MainActivity.contextualInteractLabel((1 << 31) | (6 << 25) | 1));
    }

    @Test
    public void tallyActionsUseTheirOwnNativeQuoteAndPreserveRopePriority() {
        final int tag = (1 << 31) | 1;
        final int sale = tag | (2 << 25) | (2 << 28);
        assertEquals(R.string.take_mill_tally, MainActivity.contextualInteractLabel(tag | (1 << 25)));
        assertEquals("Sell tally stamp (+2 coins)",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), sale));
        assertEquals(R.string.record_mill_tally_claim, MainActivity.contextualInteractLabel(tag | (3 << 25)));
        assertEquals(R.string.recover_mill_tally, MainActivity.contextualInteractLabel(tag | (4 << 25)));
        assertEquals(R.string.return_mill_tally, MainActivity.contextualInteractLabel(tag | (5 << 25)));
        assertEquals(R.string.ask_kit_about_treasure, MainActivity.contextualInteractLabel(tag | (6 << 25)));
        assertEquals(0, MainActivity.contextualInteractLabel(tag | (6 << 25) | (1 << 9)));
        assertEquals(0, MainActivity.lanternFittingPrice(sale));
        assertEquals(0, MainActivity.contextualInteractLabel(sale | (1 << 9)));
    }

    @Test
    public void millWorkbenchActionsShareTheContextControlWithoutQuotingAPrice() {
        final int workbench = (7 << 16) | 1;
        assertEquals(R.string.inspect_mill_gearing, MainActivity.contextualInteractLabel(workbench | (1 << 25)));
        assertEquals(R.string.take_spare_bearing, MainActivity.contextualInteractLabel(workbench | (2 << 25)));
        assertEquals(R.string.check_mill_bearing_fit, MainActivity.contextualInteractLabel(workbench | (3 << 25)));
        assertEquals(0, MainActivity.contextualInteractLabel(workbench | (3 << 25) | (1 << 9)));
        assertEquals(0, MainActivity.lanternFittingPrice(workbench | (2 << 25)));
    }
    @Test
    public void rigTrialShowsActionsAndReadOnlyCuesInTheMillLane() {
        final int mill = 7 << 16;
        assertEquals(R.string.start_rig_leak_test, MainActivity.contextualInteractLabel(mill | (4 << 25) | 1));
        assertEquals(R.string.confirm_rig_seal, MainActivity.contextualInteractLabel(mill | (5 << 25) | 1));
        assertEquals(R.string.rig_leak_test_in_progress, MainActivity.contextualInteractLabel(mill | (6 << 25)));
        assertEquals(R.string.rig_leak_test_return_to_dry, MainActivity.contextualInteractLabel(mill | (7 << 25)));
        assertEquals(R.string.salvager_start_shore_practice, MainActivity.contextualInteractLabel(mill | (12 << 25) | 1));
        assertEquals(R.string.salvager_report_shore_practice, MainActivity.contextualInteractLabel(mill | (13 << 25) | 1));
        assertEquals(R.string.salvager_enter_shallows, MainActivity.contextualInteractLabel(mill | (16 << 25)));
        assertEquals(R.string.salvager_report_back, MainActivity.contextualInteractLabel(mill | (18 << 25)));
        assertEquals(R.string.seat_mill_bearing, MainActivity.contextualInteractLabel(mill | (8 << 25) | 1));
        assertEquals(R.string.turn_mill_drive, MainActivity.contextualInteractLabel(mill | (9 << 25) | 1));
        assertEquals(R.string.take_breathing_rig, MainActivity.contextualInteractLabel(mill | (10 << 25) | 1));
        assertEquals(R.string.mill_drive_turning, MainActivity.contextualInteractLabel(mill | (11 << 25)));
        assertEquals(0, MainActivity.lanternFittingPrice(mill | (11 << 25)));
    }

    @Test
    public void relicDealerShowsTheTradeConversationAction() {
        assertEquals("Talk", MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(),
                Integer.MIN_VALUE | (1 << 28) | 1));
        final int tradePrompt = (7 << 16) | (52 << 25) | 1;
        assertEquals(R.string.ask_relic_dealer_trade, MainActivity.contextualInteractLabel(tradePrompt));
        assertEquals("Ask about trade", MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), tradePrompt));
        assertEquals(0, MainActivity.contextualRiverSeconds(tradePrompt));
    }

    @Test
    public void ordinarySilverOffersConversationAfterSaleAndShowsTheNativePriceBeforeSale() {
        final int tag = 7 << 16;
        assertEquals(R.string.take_ordinary_silver,
                MainActivity.contextualInteractLabel(tag | (53 << 25) | 1));
        assertEquals("Take ordinary silver",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), tag | (53 << 25) | 1));
        assertEquals(0, MainActivity.contextualInteractLabel(tag | (54 << 25)));
        assertEquals(R.string.talk_to_relic_dealer,
                MainActivity.contextualInteractLabel(tag | (54 << 25) | 1));
        assertEquals("Talk to the relic dealer",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), tag | (54 << 25) | 1));
        assertEquals(R.string.sell_ordinary_silver,
                MainActivity.contextualInteractLabel(tag | (56 << 25) | 1));
        assertEquals(2, MainActivity.contextualOrdinarySilverPrice(tag | (56 << 25) | 1));
        assertEquals("Sell ordinary silver (+2 coins)",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), tag | (56 << 25) | 1));
        assertEquals(0, MainActivity.contextualOrdinarySilverPrice(tag | (54 << 25)));
    }

    @Test
    public void privyRagLabelsRequireTheirActionBitAndUseNoPriceOrCountdown() {
        final int take = 7 << 16;
        final int pass = take | (63 << 25);
        assertEquals(0, MainActivity.contextualInteractLabel(take));
        assertEquals(0, MainActivity.contextualInteractLabel(pass));
        assertEquals("Take a clean rag",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), take | 1));
        assertEquals("Pass the rag",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), pass | 1));
        assertEquals(0, MainActivity.contextualRiverSeconds(take | 1));
        assertEquals(0, MainActivity.contextualOrdinarySilverPrice(pass | 1));
    }

    @Test
    public void shoreBreathDetailsKeepUntimedApproachAndExposeCeilingCountdowns() {
        final int mill = 7 << 16;
        assertEquals(R.string.salvager_enter_shallows,
                MainActivity.contextualInteractLabel(mill | (16 << 25)));
        assertEquals(R.string.salvager_recover_breath,
                MainActivity.contextualInteractLabel(mill | (19 << 25)));
        assertEquals(R.string.salvager_enter_shallows_timed,
                MainActivity.contextualInteractLabel(mill | (20 << 25)));
        assertEquals(1, MainActivity.contextualRiverSeconds(mill | (20 << 25)));
        assertEquals(R.string.salvager_enter_shallows_timed,
                MainActivity.contextualInteractLabel(mill | (27 << 25)));
        assertEquals(8, MainActivity.contextualRiverSeconds(mill | (27 << 25)));
        assertEquals(R.string.salvager_retreat_timed,
                MainActivity.contextualInteractLabel(mill | (36 << 25)));
        assertEquals(16, MainActivity.contextualRiverSeconds(mill | (51 << 25)));
        assertEquals(0, MainActivity.contextualRiverSeconds(mill | (19 << 25)));
        assertEquals(0, MainActivity.contextualRiverSeconds(20 << 25));
        assertEquals("Wade to rail · 8 s",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), mill | (27 << 25)));
        assertEquals("Return to dry · 4 s",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), mill | (39 << 25)));
        assertEquals("Back to dry stone",
                MainActivity.contextualInteractText(RuntimeEnvironment.getApplication(), mill | (19 << 25)));
    }

    @Test
    public void timedShoreLabelsFitTheCompactTouchSlotAtMaximumFontScale() {
        final Configuration maximumFont = new Configuration(
                RuntimeEnvironment.getApplication().getResources().getConfiguration());
        maximumFont.fontScale = 2.0f;
        maximumFont.densityDpi = DisplayMetrics.DENSITY_MEDIUM;
        final Context context = RuntimeEnvironment.getApplication().createConfigurationContext(maximumFont);
        final FrameLayout root = (FrameLayout) LayoutInflater.from(context)
                .inflate(R.layout.activity_main, null, false);
        root.findViewById(R.id.menu_scrim).setVisibility(View.GONE);
        root.findViewById(R.id.diagnostics_panel).setVisibility(View.GONE);
        final Button interact = root.findViewById(R.id.interact_button);
        interact.setVisibility(View.VISIBLE);
        final int width = 320;
        final int height = 568;
        root.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, width, height);
        final int mill = 7 << 16;
        for (final int detail : new int[] {19, 20, 27, 36, 43}) {
            interact.setText(MainActivity.contextualInteractText(context, mill | (detail << 25)));
            interact.measure(View.MeasureSpec.makeMeasureSpec(interact.getWidth(), View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(interact.getHeight(), View.MeasureSpec.EXACTLY));
            assertNotNull("timed action must produce a text layout", interact.getLayout());
            assertTrue("timed action must remain at most two compact lines",
                    interact.getLayout().getLineCount() <= 2);
            for (int line = 0; line < interact.getLayout().getLineCount(); ++line)
                assertEquals("timed action must not be ellipsized", 0,
                        interact.getLayout().getEllipsisCount(line));
        }
    }

    @Test
    public void hearthTalkBearingFitsTheExistingTouchableActionTarget() {
        final Context context = RuntimeEnvironment.getApplication();
        final FrameLayout root = (FrameLayout) LayoutInflater.from(context)
                .inflate(R.layout.activity_main, null, false);
        final Button interact = root.findViewById(R.id.interact_button);
        interact.setVisibility(View.VISIBLE);
        interact.setOnClickListener(view -> { });
        final int width = 320;
        final int height = 568;
        root.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, width, height);
        final Rect centered = new Rect(interact.getLeft(), interact.getTop(), interact.getRight(), interact.getBottom());
        assertTrue("talk remains a reachable touch action", centered.width() >= 48 && centered.height() >= 48);
        for (final int direction : new int[] {1, 2, 3}) {
            final String label = MainActivity.contextualInteractText(context,
                    (1 << 14) | 1 | (direction << 25));
            interact.setText(label);
            interact.setContentDescription(label);
            interact.measure(View.MeasureSpec.makeMeasureSpec(centered.width(), View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(centered.height(), View.MeasureSpec.EXACTLY));
            assertNotNull("bearing label receives a text layout", interact.getLayout());
            assertEquals("compact bearing label uses the intended two lines", 2,
                    interact.getLayout().getLineCount());
            for (int line = 0; line < interact.getLayout().getLineCount(); line++)
                assertEquals("bearing remains fully readable", 0, interact.getLayout().getEllipsisCount(line));
            assertTrue("bearing stays inside the original touch target",
                    interact.getLayout().getHeight() <= centered.height() - interact.getCompoundPaddingTop() -
                            interact.getCompoundPaddingBottom());
            assertEquals("label does not move or resize the action target", centered,
                    new Rect(interact.getLeft(), interact.getTop(), interact.getRight(), interact.getBottom()));
            assertTrue("the existing action remains clickable", interact.performClick());
        }
    }

    private static Rect bounds(final View view) {
        return new Rect(view.getLeft(), view.getTop(), view.getRight(), view.getBottom());
    }

    private static void requireRenderedVariation(final Bitmap bitmap, final Rect bounds) {
        final Set<Integer> colours = new HashSet<>();
        for (int y = bounds.top + 2; y < bounds.bottom - 2; y += 2) {
            for (int x = bounds.left + 2; x < bounds.right - 2; x += 2) {
                colours.add(bitmap.getPixel(x, y));
            }
        }
        assertTrue("button must produce rendered background/text pixels; colours=" +
                           colours.size(), colours.size() >= 4);
    }

    @Test
    public void rayQueryComputeLaunchRequirementIsExplicitAndDebugOnly() {
        final Intent required = new Intent()
                .putExtra("horde_require_rayquery_compute", true);
        final Intent explicitlyDisabled = new Intent()
                .putExtra("horde_require_rayquery_compute", false);

        assertTrue("an explicit Debug launch may require the compute backend",
                   MainActivity.shouldRequireRayQueryCompute(true, required));
        assertFalse("a Release launch must reject the same private validation flag",
                    MainActivity.shouldRequireRayQueryCompute(false, required));
        assertFalse("an explicitly disabled flag must preserve normal backend selection",
                    MainActivity.shouldRequireRayQueryCompute(true, explicitlyDisabled));
        assertFalse("an absent flag must preserve normal backend selection",
                    MainActivity.shouldRequireRayQueryCompute(true, new Intent()));
        assertFalse("a null launch intent must preserve normal backend selection",
                    MainActivity.shouldRequireRayQueryCompute(true, null));
    }

    @Test
    public void debugCheckpointMappingIncludesEveryNewOwnerReviewCapture() {
        final String[] names = {
                "pbr-sword-closeup", "pbr-torch-fire", "player-body-grips",
                "lantern-chest-unlock", "lantern-held-high", "lantern-held-low",
                "lantern-glass-transmission", "lantern-motion-extreme",
                "lantern-held-look-up", "lantern-chest-held-high",
                "player-viewmodel-grips", "player-viewmodel-forward",
                "player-viewmodel-downward-cut", "player-viewmodel-upward-slice",
                "player-viewmodel-look-up", "player-viewmodel-look-down",
                "player-viewmodel-lantern-high", "player-viewmodel-lantern-low",
                "player-viewmodel-lantern-low-parry",
                "player-viewmodel-lantern-low-look-down",
                "player-viewmodel-lantern-high-look-up",
                "layout-c-wall-panel", "layout-d-entry-breach",
                "layout-a-waterfall-own-hole", "layout-b-large-skylight",
                "layout-e-finale-opening"
        };
        final int[] ids = {100, 101, 102, 114, 116, 117, 118, 119, 134, 135,
                136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146,
                147, 148, 149, 150, 151};
        for (int index = 0; index < names.length; ++index) {
            assertEquals("debug capture name must reach its native checkpoint",
                         ids[index], MainActivity.checkpointId(names[index]));
        }
        assertEquals("unknown automation names must remain rejected", -1,
                     MainActivity.checkpointId("not-a-checkpoint"));
    }

    @Test
    public void modelledViewmodelCheckpointsRestoreTheirAuthoredCameraPose() {
        final float[][] expected = {
                {0.0f, -0.32f}, {0.0f, -0.05f}, {0.0f, -0.28f},
                {0.0f, -0.28f}, {0.0f, 0.28f}, {0.0f, -0.32f},
                {-1.5707963f, -0.30f}, {-1.5707963f, -0.30f},
                {-1.5707963f, -0.30f}, {-1.5707963f, -0.32f},
                {-1.5707963f, 0.28f}
        };
        for (int offset = 0; offset < expected.length; ++offset) {
            final float[] pose = MainActivity.developmentCheckpointViewPose(136 + offset);
            assertNotNull("development checkpoint must restore camera controls", pose);
            assertEquals("checkpoint yaw", expected[offset][0], pose[0], 0.000001f);
            assertEquals("checkpoint pitch", expected[offset][1], pose[1], 0.000001f);
        }
        assertTrue(MainActivity.developmentCheckpointViewPose(147) == null);
    }

    @Test
    public void rescueJourneyCheckpointRestoresLiveOpeningView() {
        assertEquals(192, MainActivity.checkpointId("rescue-journey-start"));
        final float[] view = MainActivity.developmentCheckpointViewPose(192);
        assertNotNull(view);
        assertEquals(3.1415927f, view[0], 0.000001f);
        assertEquals(-0.05f, view[1], 0.000001f);
        assertEquals(-1, MainActivity.checkpointId("rescue-journey-ground"));
    }

    @Test
    public void updaterComparesDebugCandidatesUsingThePublishedBaseVersion() {
        assertEquals("1.5.2", MainActivity.installedUpdateVersion("1.5.2-debug"));
        assertEquals("1.5.2-alpha.1", MainActivity.installedUpdateVersion("1.5.2-alpha.1"));
        assertEquals("", MainActivity.installedUpdateVersion(null));
        assertEquals("CHECK FOR UPDATES",
                     RuntimeEnvironment.getApplication().getString(R.string.check_for_updates));
        assertEquals("the release check requires only ordinary network access",
                     PackageManager.PERMISSION_GRANTED,
                     RuntimeEnvironment.getApplication().getPackageManager().checkPermission(
                             android.Manifest.permission.INTERNET,
                             RuntimeEnvironment.getApplication().getPackageName()));
    }

    @Test
    public void maximumFontScaleContextualControlsRenderWithoutClippingOrOverlap() {
        final Configuration maximumFont = new Configuration(
                RuntimeEnvironment.getApplication().getResources().getConfiguration());
        maximumFont.fontScale = 2.0f;
        maximumFont.densityDpi = DisplayMetrics.DENSITY_MEDIUM;
        final Context context = RuntimeEnvironment.getApplication()
                .createConfigurationContext(maximumFont);
        final FrameLayout root = (FrameLayout) LayoutInflater.from(context)
                .inflate(R.layout.activity_main, null, false);

        root.findViewById(R.id.menu_scrim).setVisibility(View.GONE);
        root.findViewById(R.id.diagnostics_panel).setVisibility(View.GONE);
        root.findViewById(R.id.developer_overlay).setVisibility(View.GONE);
        final Button interact = root.findViewById(R.id.interact_button);
        final Button toggle = root.findViewById(R.id.toggle_held_light_pose_button);
        final Button attack = root.findViewById(R.id.attack_button);
        final Button parry = root.findViewById(R.id.parry_button);
        final Button dodge = root.findViewById(R.id.dodge_button);
        interact.setVisibility(View.VISIBLE);
        interact.setText(R.string.chest_locked_until_lich_defeated);
        toggle.setVisibility(View.VISIBLE);
        attack.setVisibility(View.VISIBLE);
        parry.setVisibility(View.VISIBLE);
        dodge.setVisibility(View.VISIBLE);
        toggle.setText(R.string.lower_lantern);

        final int width = 320;
        final int height = 568;
        root.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                     View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, width, height);

        final Button[] buttons = {interact, toggle, attack, parry, dodge};
        for (final Button button : buttons) {
            assertNotNull("real text layout must be produced", button.getLayout());
            final int expectedLines = button == interact ? 2 : 1;
            assertEquals("action text must use only its authored line count", expectedLines,
                         button.getLayout().getLineCount());
            for (int line = 0; line < button.getLayout().getLineCount(); ++line) {
                assertEquals("action text must not be ellipsized", 0,
                             button.getLayout().getEllipsisCount(line));
            }
            assertTrue("text must fit the rendered vertical content box",
                       button.getLayout().getHeight() <=
                               button.getHeight() - button.getPaddingTop() -
                                       button.getPaddingBottom());
            final Rect buttonBounds = bounds(button);
            assertTrue("button must remain inside the compact viewport",
                       buttonBounds.left >= 0 && buttonBounds.top >= 0 &&
                               buttonBounds.right <= width &&
                               buttonBounds.bottom <= height);
        }
        assertFalse("contextual controls must not overlap each other",
                    Rect.intersects(bounds(interact), bounds(toggle)));
        assertFalse("INTERACT must not overload or overlap SWING",
                    Rect.intersects(bounds(interact), bounds(attack)));
        assertFalse("RAISE/LOWER must not overload or overlap PARRY",
                    Rect.intersects(bounds(toggle), bounds(parry)));
        for(int i=0;i<buttons.length;++i) for(int j=i+1;j<buttons.length;++j)
            assertFalse("reserved touch slots must not overlap",Rect.intersects(bounds(buttons[i]),bounds(buttons[j])));

        final Bitmap rendered = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        root.draw(new Canvas(rendered));
        for (final Button button : buttons) {
            requireRenderedVariation(rendered, bounds(button));
        }
    }
}
