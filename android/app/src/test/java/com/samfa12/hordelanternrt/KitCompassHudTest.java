package com.samfa12.hordelanternrt;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import android.content.Context;
import android.view.View;
import android.widget.TextView;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34, shadows=AndroidControllerIntegrationTest.Bridge.class)
public final class KitCompassHudTest {
    private MainActivity activity;

    private static Field field(String name) throws Exception {
        Field value = MainActivity.class.getDeclaredField(name);
        value.setAccessible(true);
        return value;
    }

    private void set(String name, Object value) throws Exception { field(name).set(activity, value); }
    private void update() throws Exception {
        Method method = MainActivity.class.getDeclaredMethod("updateKitCompassHud", int.class);
        method.setAccessible(true);
        method.invoke(activity, 1);
    }

    @Before public void setUp() throws Exception {
        AndroidControllerIntegrationTest fixture = new AndroidControllerIntegrationTest();
        fixture.setup();
        Field owner = AndroidControllerIntegrationTest.class.getDeclaredField("a");
        owner.setAccessible(true);
        activity = (MainActivity) owner.get(fixture);
        set("appRoot", activity.findViewById(R.id.root));
        Method create = MainActivity.class.getDeclaredMethod("createKitCompassHud");
        create.setAccessible(true);
        create.invoke(activity);
        AndroidControllerIntegrationTest.Bridge.compassState = 0;
    }

    @Test public void earnedCompassFollowsOnePublicationAndRespectsHudAndMenu() throws Exception {
        KitCompassView compass = (KitCompassView) field("kitCompassView").get(activity);
        TextView notice = (TextView) field("kitCompassNotice").get(activity);
        update();
        assertEquals(View.GONE, compass.getVisibility());
        AndroidControllerIntegrationTest.Bridge.compassState = 1 | 2 | (16 << 2);
        update();
        assertEquals(View.VISIBLE, compass.getVisibility());
        assertEquals(16, compass.frame());
        assertEquals(View.VISIBLE, notice.getVisibility());
        assertEquals(activity.getString(R.string.kit_compass_handoff), notice.getText().toString());
        assertFalse(compass.isClickable());
        assertFalse(compass.isFocusable());
        set("menuVisible", true); update();
        assertEquals(View.GONE, compass.getVisibility());
        assertEquals(View.GONE, notice.getVisibility());
        set("menuVisible", false);
        activity.getSharedPreferences("controller-integration", Context.MODE_PRIVATE).edit()
                .putBoolean("show_hud", false).apply();
        update(); assertEquals(View.GONE, compass.getVisibility());
        activity.getSharedPreferences("controller-integration", Context.MODE_PRIVATE).edit()
                .putBoolean("show_hud", true).apply();
        AndroidControllerIntegrationTest.Bridge.compassState = 1 | (48 << 2);
        update();
        assertEquals(View.VISIBLE, compass.getVisibility());
        assertEquals(48, compass.frame());
        assertEquals(View.GONE, notice.getVisibility());
    }

    @Test public void dialogueWinsAndDeathHidesNotice() throws Exception {
        AndroidControllerIntegrationTest.Bridge.compassState = 3;
        TextView notice = (TextView) field("kitCompassNotice").get(activity);
        set("chapterSubtitlePanel", new android.widget.LinearLayout(activity));
        ((View) field("chapterSubtitlePanel").get(activity)).setVisibility(View.VISIBLE);
        update(); assertEquals(View.GONE, notice.getVisibility());
        ((View) field("chapterSubtitlePanel").get(activity)).setVisibility(View.GONE);
        update(); assertEquals(View.VISIBLE, notice.getVisibility());
        set("deathOverlayVisible", true);
        update(); assertEquals(View.GONE, notice.getVisibility());
        assertEquals(View.GONE, ((View) field("kitCompassView").get(activity)).getVisibility());
        set("deathOverlayVisible", false);
        set("rtLabVisible", true);
        update(); assertEquals(View.GONE, notice.getVisibility());
        set("rtLabVisible", false);
        set("campaignMenuVisible", true);
        update(); assertEquals(View.GONE, notice.getVisibility());
        assertTrue(KitCompassHudState.decode(1 | (63 << 2)).owned);
        assertEquals(63, KitCompassHudState.decode(1 | (63 << 2)).frame);
    }
}
