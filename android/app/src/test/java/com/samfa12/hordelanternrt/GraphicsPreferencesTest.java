package com.samfa12.hordelanternrt;

import static org.junit.Assert.*;
import android.content.Context;
import android.content.SharedPreferences;
import java.lang.reflect.Proxy;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk = 34)
public final class GraphicsPreferencesTest {
    private SharedPreferences prefs;
    @Before public void setup() {
        prefs = RuntimeEnvironment.getApplication().getSharedPreferences("graphics-only-fixture", Context.MODE_PRIVATE);
        prefs.edit().clear().commit();
    }
    @Test public void migratesLegacyAppearanceAndKeepsExplicitIndependentFire() {
        prefs.edit().putInt("render_scale", 92).putInt("water_quality", 2).commit();
        GraphicsPreferences.Values a = GraphicsPreferences.confirmed(prefs);
        assertEquals(92, a.scale); assertEquals(2, a.water); assertEquals(1, a.fire);
        prefs.edit().putInt(GraphicsPreferences.FIRE, 0).commit();
        assertEquals(0, GraphicsPreferences.confirmed(prefs).fire);
    }
    @Test public void pendingCrashRetainsIntentAndConfirmedStartup() {
        GraphicsPreferences.confirm(prefs, new GraphicsPreferences.Values(68, 0, 1, 30));
        GraphicsPreferences.Values candidate = new GraphicsPreferences.Values(100, 2, 1, 60);
        assertTrue(GraphicsPreferences.markPending(prefs, candidate));
        assertTrue(GraphicsPreferences.hasPending(prefs));
        assertEquals(68, GraphicsPreferences.confirmed(prefs).scale);
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(candidate));
        GraphicsPreferences.clearAfterRestore(prefs);
        assertFalse(GraphicsPreferences.hasPending(prefs));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(candidate));
    }
    @Test public void restoreWithoutPreviewPreservesFreshMobileDefaults() {
        assertFalse(GraphicsPreferences.hasGraphicsSettings(prefs));
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.mobileDefaults()));
    }
    @Test public void restoringLegacyPendingOnlyRecordKeepsHistoricalBaselineMigration() {
        prefs.edit().putBoolean(GraphicsPreferences.PENDING, true)
                .putInt("graphics_pending_scale", 68).commit();
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
    }
    @Test public void temporalLaunchOverrideDoesNotChangeSavedPreference() {
        final android.content.Intent intent = new android.content.Intent();
        assertFalse(GraphicsPreferences.temporalForLaunch(prefs, intent, true));
        prefs.edit().putBoolean(GraphicsPreferences.TEMPORAL, true).commit();
        assertTrue(GraphicsPreferences.temporalForLaunch(prefs, intent, true));
        intent.putExtra("horde.debug.temporal", false);
        assertFalse(GraphicsPreferences.temporalForLaunch(prefs, intent, true));
        assertTrue(GraphicsPreferences.temporalForLaunch(prefs, intent, false));
        assertTrue(prefs.getBoolean(GraphicsPreferences.TEMPORAL, false));
    }
    @Test public void confirmationIsScopedAndInvalidSettingsCannotPersist() {
        prefs.edit().putInt("music_volume", 43).putBoolean("rt_lab_unlocked", true)
                .putString("report_consent_fixture", "private-choice").commit();
        assertFalse(GraphicsPreferences.markPending(prefs, new GraphicsPreferences.Values(10, 1, 0, 30)));
        assertTrue(GraphicsPreferences.confirm(prefs, GraphicsPreferences.baseline()));
        assertEquals(43, prefs.getInt("music_volume", 0));
        assertTrue(prefs.getBoolean("rt_lab_unlocked", false));
        assertEquals("private-choice", prefs.getString("report_consent_fixture", ""));
    }
    @Test public void malformedOrUnknownStoredGraphicsRecoverToUsableBaseline() {
        prefs.edit().putInt("render_scale", 150).commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        prefs.edit().putInt("render_scale", 80).putInt("graphics_schema", 99).commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        prefs.edit().remove("graphics_schema").putString("render_scale", "invalid").commit();
        assertEquals(75, GraphicsPreferences.confirmed(prefs).scale);
    }
    @Test public void snapshotRequiresCurrentGenerationAndRealPresentedDimensions() {
        long[] a = new long[28];
        a[1]=7; a[7]=800; a[8]=600; a[9]=1200; a[10]=900; a[12]=1; a[13]=1;
        a[22]=GraphicsPreferences.SHADOW_CURRENT; a[23]=GraphicsPreferences.SHADOW_CURRENT;
        assertTrue(GraphicsPreferences.presented(a, 7));
        assertFalse(GraphicsPreferences.presented(a, 8));
        a[13]=0; assertFalse(GraphicsPreferences.presented(a, 7));
        a[13]=1; a[7]=0; assertFalse(GraphicsPreferences.presented(a, 7));
        a[7]=800; a[22]=0; assertFalse(GraphicsPreferences.presented(a, 7));
        a[22]=1; a[23]=0; assertFalse(GraphicsPreferences.presented(a, 7));
        assertFalse(GraphicsPreferences.presented(new long[19], 7));
        assertFalse(GraphicsPreferences.presented(new long[20], 7));
        assertFalse(GraphicsPreferences.presented(new long[22], 7));
        assertFalse(GraphicsPreferences.presented(null, 7));
    }
    @Test public void schemaOneMigrationDefaultsOnlyGlassAndKeepsPendingTuple() {
        prefs.edit().putInt("graphics_schema",1).putInt("render_scale",68).putInt("water_quality",0)
                .putInt(GraphicsPreferences.FIRE,1).putInt(GraphicsPreferences.CAP,42)
                .putBoolean(GraphicsPreferences.GLASS,false).putBoolean(GraphicsPreferences.PENDING,true)
                .putInt("graphics_pending_scale",92).putInt("graphics_pending_water",2)
                .putInt("graphics_pending_fire",0).putInt("graphics_pending_cap",15)
                .putBoolean(GraphicsPreferences.PENDING_GLASS,false).commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(new GraphicsPreferences.Values(68,0,1,42,true)));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(new GraphicsPreferences.Values(92,2,0,15,true)));
        assertTrue(GraphicsPreferences.hasPending(prefs));
        // First new transient Off request can coexist with a schema1 confirmed tuple.
        GraphicsPreferences.Values off=new GraphicsPreferences.Values(63,1,0,30,false);
        assertTrue(GraphicsPreferences.markPending(prefs,off));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(off));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(new GraphicsPreferences.Values(68,0,1,42,true)));
        assertTrue(GraphicsPreferences.confirm(prefs,off));
        assertEquals(GraphicsPreferences.SCHEMA,prefs.getInt("graphics_schema",0));
        assertFalse(GraphicsPreferences.hasPending(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(off));
        prefs.edit().putBoolean(GraphicsPreferences.PENDING,true).commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(off));
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(off));
    }
    @Test public void malformedGlassOrSnapshotBooleanCannotBecomePresentedOrPersistedIntent() {
        prefs.edit().putInt("graphics_schema",2).putInt("render_scale",92)
                .putString(GraphicsPreferences.GLASS,"Off").commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        long[] a=new long[28]; a[1]=7; a[7]=800; a[8]=600; a[9]=1200; a[10]=900; a[12]=2; a[13]=1;
        a[22]=GraphicsPreferences.SHADOW_CURRENT; a[23]=GraphicsPreferences.SHADOW_CURRENT;
        assertTrue(GraphicsPreferences.presented(a,7));
        a[20]=2; assertFalse(GraphicsPreferences.presented(a,7));
        a[20]=1; a[21]=-1; assertFalse(GraphicsPreferences.presented(a,7));
    }
    @Test public void pendingScaleChoicesPreserveFresh33UntilExplicitlySaved() {
        assertEquals(25, BuildConfig.MIN_RENDER_SCALE_PERCENT);
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.mobileDefaults()));
        assertEquals(33, GraphicsPreferences.mobileDefaults().scale);
        assertFalse(GraphicsPreferences.mobileDefaults().glassEnabled);
        for (int scale : new int[]{25,26,33,40,49}) {
            prefs.edit().clear().putInt("music_volume",43).commit();
            GraphicsPreferences.Values mobile=GraphicsPreferences.mobileDefaults();
            GraphicsPreferences.Values choice=new GraphicsPreferences.Values(scale,mobile.water,mobile.fire,
                    mobile.cap,mobile.glassEnabled,mobile.shadow,mobile.mistEnabled,mobile.dust);
            assertTrue(choice.valid());
            assertTrue(GraphicsPreferences.markPending(prefs,choice));
            assertTrue("a pending choice cannot replace fresh33",GraphicsPreferences.confirmed(prefs).same(mobile));
            assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
            assertTrue(GraphicsPreferences.confirmed(prefs).same(mobile));
            assertTrue(GraphicsPreferences.markPending(prefs,choice));
            assertTrue(GraphicsPreferences.confirm(prefs,choice));
            assertTrue("a deliberately kept resolution choice survives reload",GraphicsPreferences.confirmed(prefs).same(choice));
            assertEquals(43,prefs.getInt("music_volume",0));
            java.util.Map<String,?> before=prefs.getAll();
            for (int invalid : new int[]{-1,0,24,101}) {
                assertFalse(GraphicsPreferences.markPending(prefs,new GraphicsPreferences.Values(invalid,1,0,30)));
                assertEquals(before,prefs.getAll());
            }
        }
    }

    @Test public void explicitScalePoliciesPreserveLegacyBaselineAndStoredRecovery() {
        assertEquals(75, GraphicsPreferences.baseline().scale);
        for (int scale : new int[]{33,40}) {
            GraphicsPreferences.Values candidate=new GraphicsPreferences.Values(scale,1,0,30);
            assertTrue(candidate.valid(33)); assertFalse(candidate.valid(50));
            prefs.edit().putInt("render_scale",scale).putBoolean(GraphicsPreferences.PENDING,true)
                    .putInt("graphics_pending_scale",scale).commit();
            assertEquals(scale,GraphicsPreferences.confirmed(prefs,33).scale);
            assertEquals(75,GraphicsPreferences.confirmed(prefs,50).scale);
            assertEquals(scale,GraphicsPreferences.retainedCandidate(prefs).scale);
            assertTrue(GraphicsPreferences.hasPending(prefs));
        }
        for (int scale : new int[]{-1,0,32,34,39,41,49,101}) {
            assertFalse(GraphicsPreferences.validScale(scale,33));
            assertFalse(GraphicsPreferences.validScale(scale,50));
            assertEquals(scale >= 25 && scale <= 100, GraphicsPreferences.markPending(prefs,new GraphicsPreferences.Values(scale,1,0,30)));
        }
        assertFalse(GraphicsPreferences.validScale(75,34));
    }
    @Test public void schemaTwoMigrationPreservesGlassAndIndependentPendingButDefaultsOnlyShadows() {
        prefs.edit().putInt("graphics_schema",2).putInt("render_scale",68).putInt("water_quality",0)
                .putInt(GraphicsPreferences.FIRE,1).putInt(GraphicsPreferences.CAP,42)
                .putBoolean(GraphicsPreferences.GLASS,false).putInt(GraphicsPreferences.SHADOW,2)
                .putBoolean(GraphicsPreferences.PENDING,true).putInt("graphics_pending_schema",2)
                .putInt("graphics_pending_scale",92).putInt("graphics_pending_water",2)
                .putInt("graphics_pending_fire",0).putInt("graphics_pending_cap",15)
                .putBoolean(GraphicsPreferences.PENDING_GLASS,false)
                .putString(GraphicsPreferences.PENDING_SHADOW,"stale-schema-three-field").commit();
        GraphicsPreferences.Values oldConfirmed=new GraphicsPreferences.Values(68,0,1,42,false,1);
        GraphicsPreferences.Values oldPending=new GraphicsPreferences.Values(92,2,0,15,false,1);
        assertTrue(GraphicsPreferences.confirmed(prefs).same(oldConfirmed));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(oldPending));
        assertTrue(GraphicsPreferences.hasPending(prefs));
        GraphicsPreferences.Values newest=new GraphicsPreferences.Values(63,1,2,30,false,1);
        assertTrue(GraphicsPreferences.markPending(prefs,newest));
        assertEquals(2,prefs.getInt("graphics_schema",0));
        assertEquals(GraphicsPreferences.SCHEMA,prefs.getInt("graphics_pending_schema",0));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(oldConfirmed));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(newest));
        assertTrue(GraphicsPreferences.confirm(prefs,newest));
        // A retained older independently-versioned pending record does not inherit
        // the confirmed schema3 shadow value during interrupted recovery.
        prefs.edit().putBoolean(GraphicsPreferences.PENDING,true).putInt("graphics_pending_schema",2)
                .putInt("graphics_pending_fire",0).putInt(GraphicsPreferences.PENDING_SHADOW,2).commit();
        assertEquals(GraphicsPreferences.SHADOW_CURRENT,GraphicsPreferences.confirmed(prefs).shadow);
        assertEquals(1,GraphicsPreferences.retainedCandidate(prefs).shadow);
        assertTrue(GraphicsPreferences.hasPending(prefs));
    }
    @Test public void schemaThreeKeepsLowFireAndOnlyCurrentOrHigherShadowsAreValid() {
        for(int shadow=GraphicsPreferences.SHADOW_CURRENT;shadow<=GraphicsPreferences.SHADOW_HIGHER;++shadow) {
            GraphicsPreferences.Values choice=new GraphicsPreferences.Values(75,2,2,42,false,shadow);
            assertTrue(GraphicsPreferences.markPending(prefs,choice));
            assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(choice));
            assertTrue(GraphicsPreferences.confirm(prefs,choice));
            assertTrue(GraphicsPreferences.confirmed(prefs).same(choice));
            assertFalse(GraphicsPreferences.hasPending(prefs));
        }
        for(int schema:new int[]{1,2}) {
            prefs.edit().putInt("graphics_schema",schema).putInt(GraphicsPreferences.FIRE,2)
                    .putInt("graphics_pending_schema",schema).putInt("graphics_pending_fire",2).commit();
            assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
            assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(GraphicsPreferences.baseline()));
        }
        assertFalse(GraphicsPreferences.markPending(prefs,new GraphicsPreferences.Values(75,1,0,30,true,0)));
        assertFalse(GraphicsPreferences.confirm(prefs,new GraphicsPreferences.Values(75,1,0,30,true,0)));
        for(int invalid:new int[]{-1,3,99}) {
            assertFalse(GraphicsPreferences.markPending(prefs,new GraphicsPreferences.Values(75,1,invalid,30,true,1)));
            assertFalse(GraphicsPreferences.confirm(prefs,new GraphicsPreferences.Values(75,1,0,30,true,invalid)));
            prefs.edit().putInt("graphics_schema",3).putInt(GraphicsPreferences.FIRE,0)
                    .putInt(GraphicsPreferences.SHADOW,invalid).putInt("graphics_pending_schema",3)
                    .putInt("graphics_pending_fire",0).putInt(GraphicsPreferences.PENDING_SHADOW,invalid).commit();
            assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
            assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(GraphicsPreferences.baseline()));
        }
        prefs.edit().putString(GraphicsPreferences.SHADOW,"Higher")
                .putString(GraphicsPreferences.PENDING_SHADOW,"Lower").commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(GraphicsPreferences.baseline()));
    }
    @Test public void legacyLowerReadsAsCurrentAndPersistsOnlyThroughExplicitActions() {
        for (int schema : new int[]{3,4,5}) {
            prefs.edit().clear().putInt("graphics_schema",schema).putInt("render_scale",68)
                    .putInt("water_quality",0).putInt(GraphicsPreferences.FIRE,2).putInt(GraphicsPreferences.CAP,42)
                    .putBoolean(GraphicsPreferences.GLASS,false).putInt(GraphicsPreferences.SHADOW,0)
                    .putBoolean(GraphicsPreferences.MIST,false).putInt(GraphicsPreferences.DUST,2)
                    .putBoolean(GraphicsPreferences.PENDING,true).putInt("graphics_pending_schema",schema)
                    .putInt("graphics_pending_scale",92).putInt("graphics_pending_water",2)
                    .putInt("graphics_pending_fire",2).putInt("graphics_pending_cap",15)
                    .putBoolean(GraphicsPreferences.PENDING_GLASS,true).putInt(GraphicsPreferences.PENDING_SHADOW,0)
                    .putBoolean(GraphicsPreferences.PENDING_MIST,true).putInt(GraphicsPreferences.PENDING_DUST,1)
                    .putInt("music_volume",43).putString("unrelated_pref","keep me").commit();
            GraphicsPreferences.Values confirmed=GraphicsPreferences.confirmed(prefs);
            GraphicsPreferences.Values pending=GraphicsPreferences.retainedCandidate(prefs);
            assertEquals(GraphicsPreferences.SHADOW_CURRENT,confirmed.shadow);
            assertEquals(GraphicsPreferences.SHADOW_CURRENT,pending.shadow);
            assertEquals(0,prefs.getInt(GraphicsPreferences.SHADOW,-1));
            assertEquals(0,prefs.getInt(GraphicsPreferences.PENDING_SHADOW,-1));
            assertEquals(68,confirmed.scale); assertEquals(92,pending.scale);
            assertEquals(43,prefs.getInt("music_volume",0));
            assertEquals("keep me",prefs.getString("unrelated_pref",""));
            assertTrue(GraphicsPreferences.hasPending(prefs));
            assertTrue(GraphicsPreferences.confirm(prefs,confirmed));
            assertEquals(GraphicsPreferences.SHADOW_CURRENT,prefs.getInt(GraphicsPreferences.SHADOW,-1));
            assertEquals(0,prefs.getInt(GraphicsPreferences.PENDING_SHADOW,-1));
            assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
            assertFalse(GraphicsPreferences.hasPending(prefs));
            assertEquals(GraphicsPreferences.SHADOW_CURRENT,GraphicsPreferences.retainedCandidate(prefs).shadow);
            assertEquals(0,prefs.getInt(GraphicsPreferences.PENDING_SHADOW,-1));
            assertTrue(GraphicsPreferences.markPending(prefs,pending));
            assertEquals(GraphicsPreferences.SHADOW_CURRENT,prefs.getInt(GraphicsPreferences.PENDING_SHADOW,-1));
        }
    }
    @Test public void failedConfirmationRetainsCompletePendingTupleAndSavedRecord() {
        GraphicsPreferences.Values saved=new GraphicsPreferences.Values(68,0,1,15,false,2);
        GraphicsPreferences.Values pending=new GraphicsPreferences.Values(100,2,2,60,true,1);
        assertTrue(GraphicsPreferences.confirm(prefs,saved));
        assertTrue(GraphicsPreferences.markPending(prefs,pending));
        prefs.edit().putInt("music_volume",43).putBoolean("rt_lab_unlocked",true).commit();
        SharedPreferences failing=(SharedPreferences)Proxy.newProxyInstance(SharedPreferences.class.getClassLoader(),
                new Class<?>[]{SharedPreferences.class},(proxy,method,args)->{
                    if(!method.getName().equals("edit")) return method.invoke(prefs,args);
                    SharedPreferences.Editor editor=prefs.edit();
                    return Proxy.newProxyInstance(SharedPreferences.Editor.class.getClassLoader(),
                            new Class<?>[]{SharedPreferences.Editor.class},(editorProxy,editMethod,editArgs)->{
                                if(editMethod.getName().equals("commit")) return false;
                                Object result=editMethod.invoke(editor,editArgs);
                                return result instanceof SharedPreferences.Editor?editorProxy:result;
                            });
                });
        assertFalse(GraphicsPreferences.confirm(failing,pending));
        assertTrue(GraphicsPreferences.hasPending(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(saved));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(pending));
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
        assertFalse(GraphicsPreferences.hasPending(prefs));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(pending));
        assertEquals(43,prefs.getInt("music_volume",0)); assertTrue(prefs.getBoolean("rt_lab_unlocked",false));
    }
    @Test public void noGraphicsKeysUseMobileDefaultsWithoutWritingOrChangingUnrelatedSettings() {
        GraphicsPreferences.Values mobile = GraphicsPreferences.mobileDefaults();
        assertTrue(mobile.same(new GraphicsPreferences.Values(33,1,0,30,false,1,false,1)));
        assertEquals(50, GraphicsPreferences.confirmed(prefs,50).scale);
        assertTrue(GraphicsPreferences.baseline().same(new GraphicsPreferences.Values(75,1,0,30,true,1,true)));
        assertFalse(GraphicsPreferences.hasGraphicsSettings(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(mobile));
        prefs.edit().putInt("music_volume",43).putFloat("controls_size",1.2f)
                .putBoolean("rt_lab_unlocked",true).putString("report_draft","private").commit();
        java.util.Map<String,?> before = prefs.getAll();
        assertFalse(GraphicsPreferences.hasGraphicsSettings(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(mobile));
        assertEquals(before,prefs.getAll()); // Startup selects policy, never saves it implicitly.
        for (String key : new String[]{"render_scale","water_quality",GraphicsPreferences.FIRE,"graphics_pending"}) {
            prefs.edit().putInt(key,key.equals("render_scale")?75:1).commit();
            assertTrue("legacy or pending-only graphics metadata is not a fresh install: "+key,
                    GraphicsPreferences.hasGraphicsSettings(prefs));
            assertEquals(75,GraphicsPreferences.confirmed(prefs).scale);
            assertTrue(GraphicsPreferences.confirmed(prefs).glassEnabled);
            prefs.edit().remove(key).commit();
        }
        GraphicsPreferences.Values candidate = new GraphicsPreferences.Values(63,2,2,60,true,2,false);
        assertTrue(GraphicsPreferences.markPending(prefs,candidate));
        assertTrue(GraphicsPreferences.hasPending(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(mobile)); // Cold recovery before restore.
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(candidate));
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
        assertFalse(GraphicsPreferences.hasPending(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(mobile)); // Reopen after Revert.
        assertTrue(GraphicsPreferences.markPending(prefs,new GraphicsPreferences.Values(100,0,1,15)));
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(mobile)); // Repeated transactions retain origin.
        assertFalse(prefs.contains("render_scale")); assertFalse(prefs.contains("graphics_schema"));
        for (String key : before.keySet()) assertEquals(before.get(key),prefs.getAll().get(key));
        assertTrue(GraphicsPreferences.confirm(prefs,candidate));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(candidate));
        assertFalse(prefs.getBoolean(GraphicsPreferences.UNSTORED_MOBILE_DEFAULTS,true));
        for (int schema : new int[]{1,2,3}) {
            prefs.edit().clear().putBoolean(GraphicsPreferences.PENDING,true)
                    .putInt("graphics_pending_schema",schema).putInt("graphics_pending_scale",68).commit();
            assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
            assertTrue(GraphicsPreferences.markPending(prefs,candidate)); // New schema must not reclassify old intent.
            assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
            assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        }
    }
    @Test public void lowerFreshDefaultPreservesEveryConfirmedResolution() {
        for (int scale : new int[]{33,40,50,68,75,92,100}) {
            prefs.edit().clear().commit();
            GraphicsPreferences.Values saved = new GraphicsPreferences.Values(scale,1,0,30);
            assertTrue(GraphicsPreferences.confirm(prefs,saved));
            java.util.Map<String,?> before = prefs.getAll();
            assertEquals(scale,GraphicsPreferences.confirmed(prefs).scale);
            assertEquals(before,prefs.getAll());
            assertTrue(GraphicsPreferences.markPending(prefs,GraphicsPreferences.mobileDefaults()));
            assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
            assertEquals(scale,GraphicsPreferences.confirmed(prefs).scale);
        }
    }
    @Test public void freshDustLowDoesNotOverwriteSavedOffOrCustomDust() {
        assertEquals(1, GraphicsPreferences.mobileDefaults().dust);
        assertEquals(1, GraphicsPreferences.confirmed(prefs).dust);
        assertTrue(GraphicsPreferences.clearAfterRestore(prefs)); // Back without Use.
        assertEquals(1, GraphicsPreferences.confirmed(prefs).dust);
        assertFalse(prefs.contains(GraphicsPreferences.DUST));
        for (int dust : new int[]{0,1,2}) {
            prefs.edit().clear().putInt("music_volume",43).commit();
            GraphicsPreferences.Values saved = new GraphicsPreferences.Values(33,2,2,42,true,2,false,dust);
            assertTrue(GraphicsPreferences.confirm(prefs,saved));
            java.util.Map<String,?> before = prefs.getAll();
            assertTrue(GraphicsPreferences.confirmed(prefs).same(saved));
            assertEquals(before,prefs.getAll()); // Reading after upgrade never rewrites choices.
            assertTrue(GraphicsPreferences.markPending(prefs,GraphicsPreferences.mobileDefaults()));
            assertTrue(GraphicsPreferences.confirmed(prefs).same(saved));
            assertTrue(GraphicsPreferences.clearAfterRestore(prefs));
            assertTrue(GraphicsPreferences.confirmed(prefs).same(saved));
            assertEquals(43,prefs.getInt("music_volume",0));
        }
    }

    @Test public void schemaOneThroughFourIgnoreStaleDustAndPreserveMistSemantics() {
        for (int schema : new int[]{1,2,3,4}) {
            prefs.edit().clear().putInt("graphics_schema",schema).putInt("render_scale",68)
                    .putInt("water_quality",0).putInt(GraphicsPreferences.FIRE,schema>=3?2:1)
                    .putInt(GraphicsPreferences.CAP,42).putBoolean(GraphicsPreferences.GLASS,false)
                    .putInt(GraphicsPreferences.SHADOW,2).putBoolean(GraphicsPreferences.PENDING,true)
                    .putInt("graphics_pending_schema",schema).putInt("graphics_pending_scale",92)
                    .putInt("graphics_pending_water",2).putInt("graphics_pending_fire",schema>=3?2:0)
                    .putInt("graphics_pending_cap",15).putBoolean(GraphicsPreferences.PENDING_GLASS,false)
                    .putInt(GraphicsPreferences.PENDING_SHADOW,0).putInt(GraphicsPreferences.DUST,2)
                    .putInt(GraphicsPreferences.PENDING_DUST,1).commit();
            if(schema<4) prefs.edit().putBoolean(GraphicsPreferences.MIST,false)
                    .putBoolean(GraphicsPreferences.PENDING_MIST,false).commit(); // Old schemas cannot opt into new field.
            assertTrue(GraphicsPreferences.confirmed(prefs).same(new GraphicsPreferences.Values(
                    68,0,schema>=3?2:1,42,schema==1,schema>=3?2:1,true)));
            assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(new GraphicsPreferences.Values(
                    92,2,schema>=3?2:0,15,schema==1,1,true)));
            assertEquals(0,prefs.getInt(GraphicsPreferences.PENDING_SHADOW,-1));
            assertEquals(0,GraphicsPreferences.confirmed(prefs).dust);
            assertEquals(0,GraphicsPreferences.retainedCandidate(prefs).dust);
            assertTrue(GraphicsPreferences.hasPending(prefs));
        }
    }
    @Test public void schemaFivePersistsDustOnlyThroughPendingThenConfirmAndRejectsMalformedValues() {
        for (int dust = 0; dust <= 2; ++dust) {
            GraphicsPreferences.Values candidate = new GraphicsPreferences.Values(68,1,0,30,true,1,true,dust);
            int savedDust = GraphicsPreferences.confirmed(prefs).dust;
            assertTrue(GraphicsPreferences.markPending(prefs,candidate));
            assertEquals(5,prefs.getInt("graphics_pending_schema",0));
            assertEquals(dust,prefs.getInt(GraphicsPreferences.PENDING_DUST,-1));
            assertEquals(savedDust,GraphicsPreferences.confirmed(prefs).dust);
            assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(candidate));
            assertTrue(GraphicsPreferences.confirm(prefs,candidate));
            assertEquals(dust,prefs.getInt(GraphicsPreferences.DUST,-1));
            assertTrue(GraphicsPreferences.confirmed(prefs).same(candidate));
        }
        assertFalse(GraphicsPreferences.markPending(prefs,new GraphicsPreferences.Values(68,1,0,30,true,1,true,3)));
        prefs.edit().putString(GraphicsPreferences.DUST,"Standard").commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        GraphicsPreferences.Values saved = new GraphicsPreferences.Values(68,1,0,30,true,1,true,1);
        assertTrue(GraphicsPreferences.confirm(prefs,saved));
        assertTrue(GraphicsPreferences.markPending(prefs,saved));
        prefs.edit().putString(GraphicsPreferences.PENDING_DUST,"Low").commit();
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(GraphicsPreferences.baseline()));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(saved));
    }
    @Test public void mistOffPendingConfirmationAndAckRequireWholeSevenTuple() {
        GraphicsPreferences.Values saved=new GraphicsPreferences.Values(63,2,2,60,true,2,true);
        GraphicsPreferences.Values off=new GraphicsPreferences.Values(50,1,0,30,false,1,false);
        assertTrue(GraphicsPreferences.confirm(prefs,saved));
        prefs.edit().putInt("music_volume",43).commit();
        assertTrue(GraphicsPreferences.markPending(prefs,off));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(saved));
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(off));
        assertEquals(5,prefs.getInt("graphics_pending_schema",0));
        assertTrue(GraphicsPreferences.confirm(prefs,off));
        assertTrue(GraphicsPreferences.confirmed(prefs).same(off)); assertFalse(GraphicsPreferences.hasPending(prefs));
        assertEquals(43,prefs.getInt("music_volume",0));
        long[] ack={42,7,0,50,1,0,30,720,1490,1440,2980,0,1,1,0,50,1,0,30,1,0,0,1,1,0,0,0,0};
        assertTrue(GraphicsPreferences.presented(ack,7));
        assertTrue(GraphicsPreferences.matchesEffective(ack,off)); assertTrue(GraphicsPreferences.matchesRequested(ack,off));
        for(int index:new int[]{24,25}) {
            long[] stale=ack.clone(); stale[index]=1;
            assertFalse(GraphicsPreviewOptions.presented(stale,7,42,off));
            for(int invalid:new int[]{-1,2,99}) {
                stale[index]=invalid; assertFalse(GraphicsPreferences.presented(stale,7));
            }
        }
        for(int index:new int[]{26,27}) for(int invalid:new int[]{-1,3,99}) {
            long[] malformed=ack.clone(); malformed[index]=invalid;
            assertFalse(GraphicsPreferences.presented(malformed,7));
        }
        assertFalse(GraphicsPreferences.matchesEffective(ack,new GraphicsPreferences.Values(50,1,0,30,false,1,false,1)));
        assertFalse(GraphicsPreferences.matchesRequested(ack,new GraphicsPreferences.Values(50,1,0,30,false,1,false,1)));
        assertFalse(GraphicsPreferences.presented(java.util.Arrays.copyOf(ack,26),7));
        prefs.edit().putString(GraphicsPreferences.MIST,"Off").commit();
        assertTrue(GraphicsPreferences.confirmed(prefs).same(GraphicsPreferences.baseline()));
        prefs.edit().putString(GraphicsPreferences.PENDING_MIST,"Off").commit();
        assertTrue(GraphicsPreferences.retainedCandidate(prefs).same(GraphicsPreferences.baseline()));
    }

}
