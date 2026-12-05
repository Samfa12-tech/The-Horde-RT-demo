package com.samfa12.hordelanternrt;

import static org.junit.Assert.*;
import static org.robolectric.Shadows.shadowOf;
import android.app.ActivityManager;
import android.content.Context;
import android.content.res.Configuration;
import android.view.LayoutInflater;
import android.view.Surface;
import android.graphics.SurfaceTexture;
import android.view.View;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.Implementation;
import org.robolectric.annotation.Implements;

/** Real Activity callbacks with a fake native lifecycle, no Vulkan or device claim. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=34, shadows=SurfaceSuspensionLifecycleTest.Bridge.class)
public final class SurfaceSuspensionLifecycleTest {
    @Implements(value=ProbeBridge.class, isInAndroidSdk=false)
    public static final class Bridge {
        static boolean accept, fail, paused;
        static int starts, runtime, contextual;
        static float strafe, forward;
        static final List<Long> stops=new ArrayList<>();
        static final List<String> suspensions=new ArrayList<>();
        static final List<String> retention=new ArrayList<>();
        @Implementation protected static void __staticInitializer__() {}
        @Implementation protected static boolean setDiagnosticSurfaceSuspended(long generation, boolean suspended) {
            suspensions.add(generation+":"+suspended);
            if(fail) throw new IllegalStateException("rejected native request");
            return accept;
        }
        @Implementation protected static void stopDiagnosticSurface(long generation) { stops.add(generation); retention.add("stop:"+generation); }
        @Implementation protected static long startDiagnosticSurface(Surface surface,String directory) { ++starts; return 42L; }
        @Implementation protected static void setIdlePipelineRetentionEligible(long generation,boolean eligible) {
            retention.add("eligible:"+generation+":"+eligible);
        }
        @Implementation protected static void trimIdlePipelineCache() { retention.add("trim"); }
        @Implementation protected static int getSurfaceRuntimeState(long generation) { return runtime; }
        @Implementation protected static int getContextualControlState() { return contextual; }
        @Implementation protected static long getPlayerVitalityState() { return (3L << 32) | 3L; }
        @Implementation protected static int getPlayerLifePhase() { return 0; }
        @Implementation protected static int getFinaleEndingPhase() { return 0; }
        @Implementation protected static void setSimulationPaused(boolean value) { paused=value; }
        @Implementation protected static void setViewControls(float yaw,float pitch,float light,float x,float z,boolean crouch,boolean analogueMovement) { strafe=x; forward=z; }
        @Implementation protected static void setEntryMenu(boolean enabled,boolean side,boolean reduced,boolean play,long generation) {}
    }
    private MainActivity a;
    private static Field field(String name)throws Exception {
        Field f=MainActivity.class.getDeclaredField(name); f.setAccessible(true); return f;
    }
    private void set(String name,Object value)throws Exception { field(name).set(a,value); }
    private void call(String name)throws Exception {
        Method m=MainActivity.class.getDeclaredMethod(name); m.setAccessible(true); m.invoke(a);
    }
    @Before public void prepare()throws Exception {
        Bridge.accept=true; Bridge.fail=false; Bridge.paused=false; Bridge.starts=0; Bridge.runtime=1; Bridge.contextual=0;
        Bridge.strafe=Bridge.forward=0; Bridge.stops.clear(); Bridge.suspensions.clear(); Bridge.retention.clear();
        field("diagnosticNativeSessionStarted").setBoolean(null,true);
        a=Robolectric.buildActivity(MainActivity.class).get();
        a.setContentView(LayoutInflater.from(a).inflate(R.layout.activity_main,null));
        set("preferences",a.getSharedPreferences("surface-lifecycle",Context.MODE_PRIVATE));
        set("resumed",true); set("menuVisible",false); set("startupUpdateCheckCompleted",true);
        set("startupAssetsPrepared",true); // This fixture begins with an already-prepared live session.
        set("surfaceAvailable",true); set("surfaceStarted",true); set("surfaceRequestGeneration",31L);
        set("currentSurface",new Surface(new SurfaceTexture(0)));
        String[] names={"rtStatus","interactButton","toggleHeldLightPoseButton","parryButton"};
        int[] ids={R.id.rt_status,R.id.interact_button,R.id.toggle_held_light_pose_button,R.id.parry_button};
        for(int i=0;i<names.length;i++)set(names[i],a.findViewById(ids[i]));
    }
    @Test public void briefPauseClearsTouchAndRetainsSamePresentedGeneration()throws Exception {
        int[] pointers=(int[])field("activePointers").get(a); pointers[0]=3; pointers[1]=7;
        float[] controls=(float[])field("viewControls").get(a); controls[7]=0.5f; controls[8]=0.75f;
        set("parryTouchActive",true); ((View)field("parryButton").get(a)).setPressed(true);
        call("onPause");
        assertTrue(Bridge.paused); assertFalse(field("resumed").getBoolean(a));
        assertEquals(31L,field("surfaceRequestGeneration").getLong(a));
        assertTrue(field("surfaceStarted").getBoolean(a));
        assertArrayEquals(new int[]{-1,-1},pointers); assertEquals(0,Bridge.strafe,0); assertEquals(0,Bridge.forward,0);
        assertFalse(field("parryTouchActive").getBoolean(a));
        call("onResume");
        assertEquals(31L,field("surfaceRequestGeneration").getLong(a));
        assertEquals(List.of("31:true","31:false"),Bridge.suspensions);
        assertTrue(Bridge.stops.isEmpty()); assertEquals(0,Bridge.starts); assertFalse(Bridge.paused);
    }
    @Test public void retainedResumeKeepsMenuAndDiagnosticsPaused()throws Exception {
        for(String overlay:new String[]{"menuVisible","diagnosticsVisible"}) {
            set(overlay,true); call("onPause"); call("onResume");
            assertTrue(Bridge.paused); assertEquals(31L,field("surfaceRequestGeneration").getLong(a));
            set(overlay,false);
        }
        assertEquals(0,Bridge.starts); assertTrue(Bridge.stops.isEmpty());
    }
    @Test public void pendingColdStartRetainsTokenWithoutInventingReadiness()throws Exception {
        set("surfaceStarted",false); Bridge.runtime=0;
        call("onPause"); call("onResume");
        assertEquals(31L,field("surfaceRequestGeneration").getLong(a));
        assertFalse(field("surfaceStarted").getBoolean(a)); assertEquals(0,Bridge.starts);
    }
    @Test public void fullStopRetiresOnceAndResumeRequestsFreshGeneration()throws Exception {
        call("onPause"); call("onStop"); call("onStop");
        assertEquals(List.of(31L),Bridge.stops); assertEquals(0L,field("surfaceRequestGeneration").getLong(a));
        assertFalse(field("surfaceStarted").getBoolean(a));
        call("onResume");
        assertEquals(1,Bridge.starts); assertEquals(42L,field("surfaceRequestGeneration").getLong(a));
        assertFalse(field("surfaceStarted").getBoolean(a));
    }
    @Test public void rejectedOrFailedSuspensionFallsBackToFullRetirement()throws Exception {
        for(boolean fail:new boolean[]{false,true}) {
            prepare(); Bridge.accept=false; Bridge.fail=fail;
            call("onPause");
            assertEquals(List.of(31L),Bridge.stops); assertEquals(0L,field("surfaceRequestGeneration").getLong(a));
            call("onResume"); assertEquals(1,Bridge.starts);
        }
    }
    @Test public void rejectedResumeRetiresOldGenerationBeforeFreshStart()throws Exception {
        call("onPause"); Bridge.accept=false; call("onResume");
        assertEquals(List.of(31L),Bridge.stops); assertEquals(1,Bridge.starts);
        assertEquals(42L,field("surfaceRequestGeneration").getLong(a));
    }
    @Test public void destroyStillRetiresRetainedSurface()throws Exception {
        call("onPause"); call("onDestroy");
        assertEquals(List.of(31L),Bridge.stops); assertEquals(0L,field("surfaceRequestGeneration").getLong(a));
    }
    @Test public void foregroundAdmissionIsRefreshedForTheCurrentGeneration()throws Exception {
        ActivityManager manager=(ActivityManager)a.getSystemService(Context.ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo lowMemory=new ActivityManager.MemoryInfo(); lowMemory.lowMemory=true;
        shadowOf(manager).setMemoryInfo(lowMemory);
        call("onStop");
        assertEquals(List.of("eligible:31:false","stop:31"),Bridge.retention);
    }
    @Test public void newlyAcceptedGenerationUsesAdmissionAtRetirement()throws Exception {
        set("surfaceRequestGeneration",0L);
        call("startSurfaceIfReady");
        assertEquals(42L,field("surfaceRequestGeneration").getLong(a));
        assertTrue(Bridge.retention.isEmpty());
        call("onStop");
        assertEquals(List.of("eligible:42:true","stop:42"),Bridge.retention);
    }
    @Test public void lowRamOrLowMemoryDeniesExtendedIdleAdmission()throws Exception {
        ActivityManager manager=(ActivityManager)a.getSystemService(Context.ACTIVITY_SERVICE);
        shadowOf(manager).setIsLowRamDevice(true);
        call("stopSurface");
        assertEquals(List.of("eligible:31:false","stop:31"),Bridge.retention);
        Bridge.retention.clear();
        set("surfaceRequestGeneration",31L);
        shadowOf(manager).setIsLowRamDevice(false);
        ActivityManager.MemoryInfo lowMemory=new ActivityManager.MemoryInfo(); lowMemory.lowMemory=true;
        shadowOf(manager).setMemoryInfo(lowMemory);
        call("stopSurface");
        assertEquals(List.of("eligible:31:false","stop:31"),Bridge.retention);
    }
    @Test public void uiHiddenAloneDoesNotTrimButRealPressureDoesNotStopActiveRendering()throws Exception {
        a.onTrimMemory(android.content.ComponentCallbacks2.TRIM_MEMORY_UI_HIDDEN);
        assertTrue(Bridge.retention.isEmpty()); assertTrue(Bridge.stops.isEmpty());
        a.onTrimMemory(android.content.ComponentCallbacks2.TRIM_MEMORY_RUNNING_LOW);
        assertEquals(List.of("trim"),Bridge.retention);
        assertTrue(Bridge.stops.isEmpty()); assertEquals(31L,field("surfaceRequestGeneration").getLong(a));
    }
    @Test public void terminalRetirementRevokesAdmissionAndTrimsAfterStop()throws Exception {
        a.finish(); call("onStop");
        assertEquals(List.of("eligible:31:false","stop:31","trim"),Bridge.retention);
        assertEquals(List.of(31L),Bridge.stops);
    }
    @Test public void terminalTrimStillRunsAfterSurfaceGenerationWasAlreadyReset()throws Exception {
        a.finish(); set("surfaceRequestGeneration",0L); call("onStop");
        assertEquals(List.of("trim"),Bridge.retention);
        assertTrue(Bridge.stops.isEmpty());
    }
    @Test public void claimedLanternHudRecoversAfterStoppedSurfaceAndRotationWithoutRestaging()throws Exception {
        // Native ownership is deliberately not fabricated by this fake bridge:
        // it supplies the same settled-pose bits before and after replacement.
        // The independent C++ regression covers where those bits originate.
        String[] names={"attackButton","dodgeButton","runButton","vitalityStatus","developerOverlay"};
        int[] ids={R.id.attack_button,R.id.dodge_button,R.id.run_button,R.id.vitality_status,R.id.developer_overlay};
        for(int i=0;i<names.length;i++)set(names[i],a.findViewById(ids[i]));
        set("lastPlayerVitality",3); set("lastPlayerMaxVitality",3);
        View lantern=a.findViewById(R.id.toggle_held_light_pose_button);
        Runnable poll=(Runnable)field("runtimePoll").get(a);
        for(int settledPose:new int[]{4,2}) { // High offers Lower; Low offers Raise.
            Bridge.contextual=settledPose; poll.run();
            assertEquals(View.VISIBLE,lantern.getVisibility());
            CharSequence description=lantern.getContentDescription();
            call("onPause"); call("onStop");
            Configuration landscape=new Configuration(a.getResources().getConfiguration());
            landscape.orientation=Configuration.ORIENTATION_LANDSCAPE;
            landscape.screenWidthDp=804; landscape.screenHeightDp=381;
            a.onConfigurationChanged(landscape);
            assertEquals(View.GONE,lantern.getVisibility());
            Bridge.runtime=0; call("onResume"); poll.run();
            assertEquals("an unready replacement cannot expose actions",View.GONE,lantern.getVisibility());
            Bridge.runtime=1; poll.run();
            assertEquals(View.VISIBLE,lantern.getVisibility());
            assertEquals(description,lantern.getContentDescription());
            assertEquals(settledPose,Bridge.contextual);
            assertArrayEquals(new int[]{-1,-1},(int[])field("activePointers").get(a));
            assertEquals(0,Bridge.strafe,0); assertEquals(0,Bridge.forward,0);
        }
        for(String overlay:new String[]{"menuVisible","diagnosticsVisible","endingOverlayVisible"}) {
            set(overlay,true); poll.run(); assertEquals(View.GONE,lantern.getVisibility()); set(overlay,false);
        }
        // Transitional poses and rescue traversal suppress this control by design.
        for(int contextual:new int[]{0,(1<<9)|(4<<6)}) {
            Bridge.contextual=contextual; poll.run(); assertEquals(View.GONE,lantern.getVisibility());
        }
        Bridge.contextual=4; poll.run(); assertEquals(View.VISIBLE,lantern.getVisibility());
        assertEquals(2,Bridge.starts);
    }
}
