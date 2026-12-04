package com.samfa12.hordelanternrt;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.animation.ValueAnimator;
import android.content.ClipData;
import android.content.BroadcastReceiver;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.content.res.AssetFileDescriptor;
import android.content.res.Configuration;
import android.content.pm.ApplicationInfo;
import android.graphics.Color;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.ColorDrawable;
import android.media.AudioAttributes;
import android.media.SoundPool;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.provider.Settings;
import android.text.method.LinkMovementMethod;
import android.text.InputType;
import android.text.util.Linkify;
import android.util.Log;
import android.util.TypedValue;
import android.view.HapticFeedbackConstants;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.KeyEvent;
import android.view.InputDevice;
import android.hardware.input.InputManager;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewParent;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.Spinner;
import android.widget.ArrayAdapter;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.HorizontalScrollView;
import android.widget.PopupMenu;
import android.widget.ProgressBar;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileOutputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.URL;
import javax.net.ssl.HttpsURLConnection;
import java.nio.charset.StandardCharsets;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Arrays;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Locale;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.RejectedExecutionException;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.TimeZone;
import java.util.UUID;

import org.json.JSONObject;

public class MainActivity extends Activity {
    private boolean environmentSurveyMode;
    private boolean environmentSurveyFinishing;
    private EnvironmentSurveyRequest environmentSurveyRequest;
    private long environmentSurveyStartedAt;

    private static final String TAG = "HordeLanternAudio";
    private static final String PREFS = "horde_lantern_alpha_settings";
    private static final String PREF_MUSIC_VOLUME = "music_volume";
    private static final String PREF_CHAPTER_SUBTITLES = "chapter_subtitles_enabled";
    private static final String PREF_CHAPTER_SUBTITLE_SIZE = "chapter_subtitle_size_percent";
    private static final String PREF_CHAPTER_SUBTITLE_POSITION = "chapter_subtitle_position";
    private static final String PREF_CHAPTER_SUBTITLE_BACKING = "chapter_subtitle_backing";
    private static final String PREF_CHAPTER_SUBTITLE_YELLOW = "chapter_subtitle_yellow";
    private static final String PREF_CHAPTER_SUBTITLE_BACKING_OPACITY = "chapter_subtitle_backing_opacity";
    private static final int DEFAULT_SUBTITLE_BACKING_OPACITY = 79;
    private static final int MIN_SUBTITLE_BACKING_OPACITY = 10;
    private static final String PREF_CHAPTER_VOICE_VOLUME = "chapter_voice_volume";
    static final int SUBTITLE_POSITION_AUTO = 0;
    static final int SUBTITLE_POSITION_TOP = 1;
    static final int SUBTITLE_POSITION_BOTTOM = 2;
    static final int SUBTITLE_INPUT_TOUCH = 0;
    static final int SUBTITLE_INPUT_KEYBOARD_MOUSE_CONTROLLER = 1;
    static final String PREF_RENDER_SCALE = "render_scale";
    static final int DEFAULT_ANDROID_RT_RENDER_SCALE_PERCENT = GraphicsPreferences.mobileDefaults().scale;
    private static final String PREF_RT_LAB_UNLOCKED = "rt_lab_unlocked";
    private static final String REPORT_DIRECTORY = "reports";
    private static final String ACTION_BENCHMARK = "com.samfa12.hordelanternrt.action.BENCHMARK";
    private static final String EXTRA_BENCHMARK_RUN_ID = "horde.benchmark.run_id";
    private static final String EXTRA_BENCHMARK_WORKLOAD = "horde.benchmark.workload";
    private static final String EXTRA_BENCHMARK_MOTION = "horde.benchmark.motion";
    private static final String DEFAULT_BENCHMARK_WORKLOAD = "showcase-route-v1";
    private static final long BENCHMARK_AUTOMATION_TIMEOUT_MS = 15L * 60L * 1000L;
    private static final String TEXT_REPORT_FILE = "vulkan_capability_report.txt";
    private static final String JSON_REPORT_FILE = "vulkan_capability_report.json";
    private static final String GITHUB_RELEASE_PAGE_PREFIX =
            "https://github.com/Samfa12-tech/The-Horde-RT-demo/releases/tag/";
    private static final String SKELETON_ASSET = "models/enemies/meshy/skeleton_biped_merged_animations_v01.glb";
    private static final String SKELETON_FILE = "skeleton_biped_merged_animations_v01.glb";
    private static final String LICH_ASSET = "models/enemies/meshy/lich_placeholder_merged_animations_v01.glb";
    private static final String LICH_FILE = "lich_placeholder_merged_animations_v01.glb";
    private static final String EXTRA_DEBUG_CHECKPOINT = "horde.debug.checkpoint";
    private static final int DEBUG_COMBAT_PRACTICE_PARRY = 1;
    private static final int DEBUG_COMBAT_PRACTICE_DODGE = 2;
    private static final String EXTRA_DEBUG_CAPTURE = "horde.debug.capture";
    private static final String EXTRA_DEBUG_REPLAY = "horde.debug.replay";
    private static final String EXTRA_DEBUG_MOTION = "horde.debug.motion";
    private static final String EXTRA_DEBUG_MOTION_ID = "horde.debug.motion_id";
    private static final String EXTRA_DEBUG_WATER = "horde.debug.water_quality";
    private static final String EXTRA_DEBUG_SCALE = "horde.debug.scale";
    private static final String BELLWETHER_BENCHMARK_TRACK = "bellwether-track-v1";
    private static final int BELLWETHER_BENCHMARK_CHECKPOINT = 360;
    private static final String BELLWETHER_QUARTER_SCALE_TRACK = "bellwether-track-quarter-v1";
    private static final int BELLWETHER_QUARTER_SCALE_CHECKPOINT = 399;
    private static final String EXTRA_DEBUG_DUST = "horde.debug.dust";
    private static final String EXTRA_DEBUG_AUTOSTART = "horde.debug.autostart";
    private static final String EXTRA_DEBUG_OVERLAY = "horde.debug.overlay";
    private static final String EXTRA_DEBUG_GPU_TIMING = "horde.debug.gpu_timing";
    private static final String EXTRA_REQUIRE_RAYQUERY_COMPUTE = "horde_require_rayquery_compute";
    private static final String EXTRA_DEBUG_RT_LAB = "horde.debug.rt_lab";
    private static final String EXTRA_DEBUG_RT_WATERFALL = "horde.debug.rt_waterfall_width";
    private static final String EXTRA_DEBUG_RT_ROOF = "horde.debug.rt_roof_open";
    private static final String EXTRA_DEBUG_RT_DAWN = "horde.debug.rt_dawn_reveal";
    private static final String EXTRA_DEBUG_RT_FOG = "horde.debug.rt_fog_density";
    private static final String EXTRA_DEBUG_RT_LIGHT_GROUP = "horde.debug.rt_light_group";
    private static final String EXTRA_DEBUG_RT_LIGHT_HUE = "horde.debug.rt_light_hue";
    private static final String EXTRA_DEBUG_RT_LIGHT_INTENSITY = "horde.debug.rt_light_intensity";
    private static final String EXTRA_DEBUG_RT_FIRE_STRENGTH = "horde.debug.rt_fire_strength";
    private static final String EXTRA_DEBUG_RT_FIRE_TURBULENCE = "horde.debug.rt_fire_turbulence";
    private static final String EXTRA_DEBUG_RT_FIRE_SMOKE = "horde.debug.rt_fire_smoke";
    private static final String EXTRA_DEBUG_RT_WORKLOAD = "horde.debug.rt_workload";
    private static final String DEBUG_RETRY_ACTION =
            "com.samfa12.hordelanternrt.DEBUG_RETRY_ENCOUNTER";
    private static final int REQUEST_SAVE_BENCHMARK = 7101;
    private static final int REQUEST_SAVE_PLAYTEST = 7102;
    private static final int REQUEST_SAVE_BENCHMARK_SUMMARY = 7103;
    private BenchmarkSummaryReview benchmarkSummaryReview;
    private StatisticsReportSendControls benchmarkSummarySendControls;
    private CompatibilityReportDialog compatibilityReportDialog;
    private boolean benchmarkSummaryVisible;
    private long benchmarkSummaryFormGeneration, benchmarkSummaryPickerToken, benchmarkSummaryPickerGeneration;
    private BenchmarkSummaryReview benchmarkSummaryPickerReview;
    private CheckBox benchmarkSummaryConsent, benchmarkSummaryHardware;
    private Spinner benchmarkSummaryCooling;
    private TextView benchmarkSummaryStatus, benchmarkSummaryJson;
    private LinearLayout benchmarkSummaryTechnical;
    private Button benchmarkSummaryDetails, benchmarkSummaryDestination;
    private Button benchmarkSummaryPrepare, benchmarkSummaryCopy, benchmarkSummarySave, benchmarkSummaryEdit;
    private final ThreadPoolExecutor reportExecutor = new ThreadPoolExecutor(1, 1, 0L,
            TimeUnit.MILLISECONDS, new ArrayBlockingQueue<>(2), runnable -> {
                Thread thread = new Thread(runnable, "HordePlaytestReport");
                thread.setDaemon(true);
                return thread;
            }, new ThreadPoolExecutor.AbortPolicy());
    private PlaytestReportExport playtestExport;
    private PlaytestReportSubmission playtestSubmission;
    private AlertDialog playtestDecisionDialog;
    private boolean playtestReportVisible;
    private long playtestPickerToken;
    private long playtestFormGeneration;
    private long playtestCaptureToken;
    private long playtestCaptureStartedAt;
    private PlaytestReportVerification.Handle playtestVerification;
    private byte[] playtestPreparedPng;
    private Bitmap playtestPreviewBitmap;
    private String playtestRemoteReportId;
    private String playtestRemoteCapturedAt;
    private TextView playtestStatus;
    private Button playtestSave, playtestEdit, playtestRemotePrepare, playtestRemoteSend;
    private EditText playtestNote;
    private Spinner playtestCategory, playtestImpact;
    private CheckBox playtestConsent, playtestContext, playtestRemoteConsent,
            playtestRemoteContext, playtestRemoteScreenshot;
    private ImageView playtestPreview;
    private static final int PLATFORM_EVENT_PLAYER_FOOTSTEP = 0;
    private static final int PLATFORM_EVENT_PLAYER_SWING = 1;
    private static final int PLATFORM_EVENT_PLAYER_DAMAGED = 2;
    private static final int PLATFORM_EVENT_PLAYER_KILLED = 3;
    private static final int PLATFORM_EVENT_ENEMY_FOOTSTEP = 4;
    private static final int PLATFORM_EVENT_ENEMY_ATTACK_STARTED = 5;
    private static final int PLATFORM_EVENT_ENEMY_HIT = 6;
    private static final int PLATFORM_EVENT_ENEMY_DEFEATED = 7;
    private static final int PLATFORM_EVENT_LICH_CHARGE_STARTED = 8;
    private static final int PLATFORM_EVENT_LICH_IMPACT = 9;
    private static final int PLATFORM_EVENT_LICH_DEFEATED = 10;
    private static final int PLATFORM_EVENT_PLAYER_PARRY_SUCCEEDED = 12;
    private static final int PLATFORM_EVENT_CHEST_UNLOCKED = 13;
    private static final int PLATFORM_EVENT_CHEST_OPENED = 14;
    private static final int PLATFORM_EVENT_TORCH_EXTINGUISHED = 16;
    private static final int PLATFORM_EVENT_KEEPER_REVEAL_STARTED = 17;
    private static final int PLATFORM_EVENT_KEEPER_WARNING = 18;
    private static final int PLATFORM_EVENT_KEEPER_COMBAT_READY = 19;
    private static final int PLATFORM_EVENT_SKELETON_INCIDENTAL = 20;
    private static final int PLATFORM_EVENT_PLAYER_SWORD_ATTACHMENT_CHANGED = 22;
    private static final int PLATFORM_EVENT_SKELETON_ENCOUNTER_WARNING = 23;
    private static final int PLATFORM_EVENT_PARRY_PREPARE_CUE = 24;
    private static final int PLATFORM_EVENT_LICH_DISCHARGE_WARNING = 25;
    private static final int PLATFORM_EVENT_PLAYER_WET_FOOTSTEP = 26;
    private static final float PLAYER_DRY_FOOTSTEP_GAIN = 0.29f;
    private static final float PLAYER_WET_FOOTSTEP_GAIN = 1.0f;
    private static final int PLATFORM_EVENT_WATERFALL_CONTACT = 27;
    private static final int PLATFORM_EVENT_FOREST_BIRD = 28;
    private static final int PLATFORM_EVENT_FOREST_BIRD_STOPPED = 29;
    private static final int PLATFORM_EVENT_FOREST_CRICKETS = 30;
    private static final int PLATFORM_EVENT_POND_FROGS = 31;
    private static final int EQUIPMENT_AUDIO_SWORD_DRAW = 1;
    private static final int EQUIPMENT_AUDIO_SWORD_SHEATH = 2;
    private static final int ENTITY_LICH = 3;
    private static final int PLAYER_ALIVE = 0;
    private static final int PLAYER_DYING = 1;
    private static final int PLAYER_DEAD = 2;
    private static final int FINALE_ENDING_COMPLETE = 4;
    private static final int WATER_QUALITY_OFF = 0;
    private static final int WATER_QUALITY_MOBILE = 1;
    private static final int WATER_QUALITY_HIGH = 2;
    private static final int HAPTIC_SWING = 0;
    private static final int HAPTIC_DAMAGE = 1;
    private static final int HAPTIC_FATAL = 2;
    private static final int HAPTIC_PARRY = 3;
    private static final long ENEMY_IMPACT_FALL_DELAY_MILLISECONDS = 140L;
    private static final long COMBAT_TEACHING_PROMPT_REFRESH_MILLISECONDS = 32L;
    private static final int CONTEXTUAL_INTERACT = 1;
    private static final int CONTEXTUAL_RAISE = 2;
    private static final int CONTEXTUAL_LOWER = 4;
    private static final int CHEST_PROMPT_SHIFT = 3;
    private static final int CHEST_PROMPT_MASK = 7 << CHEST_PROMPT_SHIFT;
    private static final int RESCUE_PROMPT_SHIFT = 6;
    private static final int RESCUE_PROMPT_MASK = 7 << RESCUE_PROMPT_SHIFT;
    private static final int CONTEXTUAL_RESCUE_MODE = 1 << 9;
    private static final int CONTEXTUAL_FLASK_UPGRADE = 1 << 12;
    private static final int CONTEXTUAL_BELLWETHER_OPTIONAL_ACTION = 1 << 31;
    private static final int CONTEXTUAL_LOCAL_READING_OPEN = 1 << 28;
    private static final int CONTEXTUAL_STOCK_LEDGER = 1 << 29;
    private static final int CONTEXTUAL_RAISE_OBJECTIVE = 1 << 13;
    private static final int CONTEXTUAL_TAVERN_TALK = 1 << 14;
    private static final int CONTEXTUAL_TAVERN_DIRECTIONS = 1 << 15;
    private static final int CONTEXTUAL_ARCHIVE_SHIFT = 16;
    private static final int CONTEXTUAL_ARCHIVE_MASK = 7;
    private static final int CONTEXTUAL_MILL_TAG = 7;
    private static final int CONTEXTUAL_RECORD_KEEPER_SHIFT = 19;
    private static final int CONTEXTUAL_RECORD_KEEPER_MASK = 3;
    private static final int CONTEXTUAL_TAVERN_DOOR_SHIFT = 22;
    private static final int CONTEXTUAL_TAVERN_DOOR_MASK = 3;
    private static final int CONTEXTUAL_RECORD_KEEPER_EXTENDED = 1 << 24;
    private static final int CONTEXTUAL_RERAISE_OBJECTIVE = 1 << 21;
    private static final int CHEST_PROMPT_NONE = 0;
    private static final int CHEST_PROMPT_LOCKED = 1;
    private static final int CHEST_PROMPT_OPEN = 2;
    private static final int CHEST_PROMPT_OPENING = 3;
    private static final int CHEST_PROMPT_CLAIM = 4;
    private static final int CHEST_PROMPT_UNLOCKING = 5;

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final ExecutorService updateExecutor = Executors.newSingleThreadExecutor();
    private final float[] viewControls = {0.0f, 0.0f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    private final int[] activePointers = {-1, -1};
    private final AndroidControllerInput controllerInput = new AndroidControllerInput();
    private boolean controllerMode, controllerFrameScheduled;
    private long debugContextualGeneration = -1;
    private int debugContextualBits = Integer.MIN_VALUE, debugContextualGates = -1;
    private String lastHudLayoutWitness;
    private Configuration lastAppliedConfiguration;
    private boolean controllerWindowFocused = true;
    private long controllerFrameTime;
    private InputManager inputManager;
    private AlertDialog controllerDialog;
    private final ArrayList<AlertDialog> controllerDialogs = new ArrayList<>();
    private final Set<AlertDialog> controllerFocusedDialogs = new HashSet<>();
    private TextView controllerPrompt;
    private TextView combatTeachingPrompt;
    private AlertDialog combatTeachingCardDialog;
    private long combatTeachingCardToken;
    private long respondedCombatTeachingCard;
    private FrameLayout appRoot;
    private KitCompassView kitCompassView;
    private TextView kitCompassNotice;
    private LinearLayout chapterSubtitlePanel;
    private ScrollView chapterSubtitleScroll;
    private TextView chapterSubtitleText;
    private long chapterSubtitleGeneration = Long.MIN_VALUE;
    private boolean chapterSubtitleShowsLocalReading;
    private long chapterDialogueSkipPendingGeneration = Long.MIN_VALUE;
    private final ChapterSubtitlePlacement chapterSubtitlePlacement = new ChapterSubtitlePlacement();
    private int latestSubtitleInputMode = SUBTITLE_INPUT_TOUCH;
    private long chapterVoiceGeneration = Long.MIN_VALUE;
    private int chapterVoiceStream;
    private PrivateLichRevivalAudio privateLichRevivalAudio;
    private int privateRevivalSoundId;
    private long privateRevivalAudioGeneration;
    private int chapterAmbienceStream;
    private int kitAnkleStream;
    private boolean chapterAmbienceDialogueActive;
    private boolean chapterVoicePaused;
    private boolean chapterSubtitleOverflowReported;
    private String combatTeachingFadeText = "";
    private boolean combatAttackCueVisible;
    private boolean combatPracticeCueVisible;
    private int combatTeachingFadeOpacity;
    private long combatTeachingFadeStartedAtMs;
    private final InputManager.InputDeviceListener controllerDevices = new InputManager.InputDeviceListener() {
        @Override public void onInputDeviceAdded(int deviceId) { /* Connection alone never takes over touch. */ }
        @Override public void onInputDeviceChanged(int deviceId) {
            if(deviceId!=controllerInput.activeDeviceId())return;
            // Capability/range changes are not a disconnect. Motion reads a fresh device/range.
            InputDevice device=InputDevice.getDevice(deviceId);
            if(device==null || (!device.supportsSource(InputDevice.SOURCE_GAMEPAD) &&
                    !device.supportsSource(InputDevice.SOURCE_JOYSTICK))) { onInputDeviceRemoved(deviceId); return; }
            suspendControllerInput(false); requestControllerFrame();
        }
        @Override public void onInputDeviceRemoved(int deviceId) {
            if (deviceId != controllerInput.activeDeviceId()) return;
            final boolean pause = controllerMode && canSendGameplayAction();
            controllerInput.removeDevice(deviceId);
            suspendControllerInput(true);
            if (pause) showMainMenu(false);
        }
    };
    private final Map<String, Integer> sounds = new HashMap<>();
    private final Set<Integer> loadedSounds = new HashSet<>();

    private SharedPreferences preferences;
    private SurfaceView surfaceView;
    private LivePlaytestLink livePlaytestLink;
    private Surface currentSurface;
    private FrameLayout menuScrim;
    private ScrollView diagnosticsPanel;
    private TextView reportTextView;
    private TextView rtStatus;
    private TextView developerOverlay;
    private Button menuButton;
    private TextView vitalityStatus;
    private LinearLayout flaskPanel, flaskTouchActions;
    private TextView flaskStatus, flaskHint;
    private Button drinkFlaskButton, restButton;
    private long flaskLessonUntil;
    private int flaskPreviousCapacity, flaskLessonResource, flaskPreviousCharges=-1,
            flaskPreviousAction,flaskPreviousHint=-1;
    private boolean flaskFirstLessonShown, flaskPickupLessonShown, flaskLayoutListenerInstalled;
    private int flaskLayoutWidth=-1,flaskLayoutTop=-1,flaskLayoutStart=-1,flaskLayoutBacking;
    private TextView keeperRevealTitle;
    private Button attackButton;
    private Button parryButton;
    private Button dodgeButton;
    private Button runButton;
    private Button crouchButton;
    private int crouchControlKeys;
    private int crouchBlockedControlKeys;
    private boolean crouchTraversalOwned;
    private PressActionButton swingTouch, dodgeTouch;
    private boolean runToggleEnabled;
    private Button interactButton;
    private Button toggleHeldLightPoseButton;
    private boolean parryRequestedOnTouchDown;
    private boolean parryTouchActive;
    private int parryTouchPointerId = -1;
    private boolean publishedGuardHeld,publishedAttackHeld;
    private int publishedAttackSource;
    private boolean keyboardGuardHeld;
    private SoundPool soundPool;
    private HordeAmbiencePlayback waterfallPlayback;
    private MenuAmbiencePlayback menuAmbience;
    private final int[] menuAmbienceMix = {7, 21};
    private SharedPreferences menuAmbienceTuningPreferences;
    private volatile HordeMusicPlayback musicPlayback;
    private Vibrator vibrator;
    private String reportText = "";
    private boolean resumed;
    private boolean surfaceAvailable;
    private boolean surfaceStarted;
    private long surfaceRequestGeneration;
    private boolean terminalIdlePipelineTrimSignalled;
    private static volatile boolean diagnosticNativeSessionStarted;
    private boolean menuVisible = true;
    private boolean entryMenuEnabled;
    private boolean entryMenuSidePage;
    private boolean entryPlayRequested;
    private boolean entryMenuFailed;
    private LinearLayout entryMenuPanel;
    private TextView entryMenuStatus;
    private ProgressBar entryMenuProgress;
    private Button entryPlayButton;
    private Button entrySettingsButton;
    private Button entryMoreButton;
    private boolean diagnosticsVisible;
    private boolean diagnosticsErrorState;
    private boolean autoDiagnosticsShown;
    private boolean firstMenu = true;
    private AlertDialog backExitDialog;
    private int swingVariant;
    private int playerStepVariant;
    private int enemyStepVariant;
    private int diagnosticsRefreshTick;
    private int pendingDebugCheckpoint = -1;
    private int pendingDebugCombatPractice = -1;
    private boolean pendingDebugCapture;
    private boolean pendingDebugReplay;
    private String pendingDebugMotion, pendingDebugMotionId;
    private PerformanceProfileRequest.PresentationGate pendingDebugMotionGraphics;
    private boolean bellwetherBenchmarkTrackLaunch;
    private boolean debugMotionActive;
    private boolean debugAutomationAutostart;
    private boolean developerOverlayVisible;
    private boolean debugCaptureUiSuppressed;
    private int verticalProofFeedbackCheckpoint = -1;
    private int verticalProofFeedbackDiagnosticCount;
    private boolean benchmarkRunning;
    private long openingBenchmarkRequest, openingBenchmarkRequestGeneration;
    private boolean openingBenchmarkCancelRequested, openingBenchmarkBlocked;
    private Button openingBenchmarkButton;
    private Button openingBenchmarkProvisionalButton;
    private boolean openingBenchmarkProvisional;
    private OpeningBenchmarkOutput openingBenchmarkOutput;
    // Process lifetime fallback covers finish/swipe without onSaveInstanceState.
    // This immutable DTO contains no View, Context, renderer or mutable phase.
    private static OpeningBenchmarkClient openingBenchmarkClientFallback;
    private OpeningBenchmarkClient openingBenchmarkRecoveryClient;
    private boolean openingBenchmarkRecovered, openingBenchmarkRecoveredComplete;
    private boolean openingBenchmarkRecoveryRejected, openingBenchmarkRecoveryLaunch, openingBenchmarkRecoveryStoragePending;
    private boolean benchmarkStatusExpanded;
    private String benchmarkProgressLabel="", benchmarkProgressRaw="";
    private boolean benchmarkReportVisible;
    private View.OnLayoutChangeListener configurationLayoutListener;
    private String latestBenchmarkReport = "";
    private String benchmarkAutomationId;
    private String benchmarkAutomationWorkload = DEFAULT_BENCHMARK_WORKLOAD;
    private String benchmarkAutomationMotionScenario;
    private boolean benchmarkAutomationPending;
    private boolean benchmarkAutomationFinishing;
    private long benchmarkAutomationStartedAt;
    private BroadcastReceiver debugRetryReceiver;
    private boolean deathOverlayVisible;
    private boolean endingOverlayVisible;
    private boolean endingOverlayDismissed;
    private boolean rtLabUnlocked;
    private boolean rtLabNewlyUnlocked;
    private boolean debugRtLabAccess;
    private boolean rtLabVisible;
    private boolean graphicsVisible, graphicsCloseAfterRevert, graphicsRecovering, graphicsAwaitingRestore;
    private GraphicsPreferences.Values graphicsConfirmed, graphicsDraft, graphicsSubmitted;
    private TextView graphicsSelectionSummary;
    private boolean graphicsBusy;
    private boolean interfaceVisible;
    private String graphicsRecoveryNotice;
    private boolean graphicsPreviewWanted, graphicsPreviewPaused, graphicsPreviewMotion, graphicsSceneRestoring;
    private int graphicsPreviewCamera;
    private GraphicsPreferences.Values graphicsOriginalPreviewDraft;
    private GraphicsPreferences.Values graphicsRestoreDraftAfterPreview;
    private int graphicsPreviewChoice = GraphicsPreviewOptions.RESOLUTION;
    private boolean graphicsPreviewImageOnly;
    private final Button[] graphicsOptionButtons = new Button[8];
    private final GraphicsViewportState graphicsPageViewport = new GraphicsViewportState("graphics-page");
    private final GraphicsViewportState graphicsPreviewViewport = new GraphicsViewportState("graphics-preview");
    private Button graphicsDetailsButton, graphicsImageButton, graphicsControlsButton;
    private double graphicsPreviewPerformanceEpochFloor;
    private long graphicsPreviewPerformanceGeneration, graphicsNextFpsUpdate;
    private double graphicsDisplayedFps = Double.NaN, graphicsDisplayedFpsEpoch;
    private PopupMenu graphicsOptionsPopup;
    private double graphicsPreviewModalEpoch;
    private String graphicsLiveChoiceError;
    private AlertDialog graphicsDetailsDialog;
    private TextView graphicsDetailsTelemetry;
    private LinearLayout graphicsDetailsPanel;
    private String graphicsPreviewDetailsText = "Waiting for current RT preview presentation.";
    private double[] graphicsPreviewDetailsSamples = new double[9];
    private PreviewTimingGraphView graphicsGraph;
    private LinearLayout graphicsPanel;
    private long graphicsRequestSerial, graphicsPollTime, graphicsConfirmationStarted;
    // UI elapsed-real-time measurements are separate from the native steady
    // clock. Their timestamps must never be subtracted across that boundary.
    private long graphicsLatencySerial, graphicsLatencyRequestNs, graphicsLatencyPollDueNs;
    private long graphicsLatencyMaxPollLatenessNs;
    private int graphicsLatencyPollCount;
    private TextView graphicsTelemetry;
    private String graphicsDetailedStatus = "";
    private Button graphicsApply, graphicsRevert, graphicsBack;
    // Only an explicit Apply owns persistence; live preview comparisons never do.
    private long graphicsSaveSerial, graphicsSaveGeneration;
    private boolean rtLabReturnToEnding;
    private TextView rtLabTelemetry;
    private int rtWaterfallWidthPercent = 100;
    private boolean rtRoofOverrideEnabled;
    private int rtRoofOpenPercent;
    private boolean rtDawnOverrideEnabled;
    private int rtDawnRevealPercent;
    private int rtFogDensityPercent = 100;
    private int rtFireStrengthPercent = 100;
    private int rtFireTurbulencePercent = 100;
    private int rtFireSmokePercent = 100;
    private int rtGlassVisibilityPercent;
    private int rtGlassTransmissionPercent = 94;
    private int rtGlassIorHundredths = 152;
    private int rtGlassRoughnessPercent = 12;
    private int rtLightGroup;
    private final int[] rtLightHueDegrees = {0, 0, 0, 0};
    private final int[] rtLightIntensityPercent = {100, 100, 100, 100};
    private int rtWorkloadPreset = 1;
    private int keyboardFlaskHeld,keyboardFlaskBlocked;
    private boolean startupAssetsPrepared,startupAssetsPending,startupAssetsFailed,startupUiVisible,startupEntryFailed;
    private long startupAssetsAttempt,entryMenuAdmittedGeneration, startupCompatibilityAttempt;
    private int startupShownRuntime=-1;
    private boolean retryPending, confirmedRetryPending;
    private long campaignEndRequest,campaignEndRequestGeneration;
    private boolean campaignEndPending,campaignEndFromDeath,campaignEndFromEnding;
    private AlertDialog campaignEndFailureDialog;
    private long confirmedRetryRequestFloor, confirmedRetryStarted;
    private boolean updateCheckInFlight;
    private boolean updatePromptShown;
    private boolean startupUpdateCheckScheduled;
    private boolean startupUpdateCheckCompleted;
    private String pendingUpdateDecision;
    private boolean pendingUpdateManualRequest;
    private int lastPlayerLifePhase = PLAYER_ALIVE;
    private int lastPlayerVitality = 3;
    private int lastPlayerMaxVitality = 3;
    private boolean lastPlayerHalfHeart;
    private long delayedGameplayFeedbackGeneration;
    static int renderScalePercent(final SharedPreferences preferences) {
        return preferences.getInt(PREF_RENDER_SCALE,
                DEFAULT_ANDROID_RT_RENDER_SCALE_PERCENT);
    }

    static void persistRenderScaleSelection(final SharedPreferences preferences,
                                            final int percentage) {
        preferences.edit().putInt(PREF_RENDER_SCALE, percentage).apply();
    }

    private final Runnable runStartupUpdateCheck = () -> {
        startupUpdateCheckScheduled = false;
        if (!resumed || startupUpdateCheckCompleted) return;
        startupUpdateCheckCompleted = true;
        checkForUpdates(false);
    };
    private final Runnable refreshRtLabTelemetry = new Runnable() {
        @Override public void run() {
            if (!rtLabVisible || rtLabTelemetry == null) return;
            final float gpuMs = ProbeBridge.getRtGpuFrameTimeMilliseconds();
            final long samples = ProbeBridge.getRtGpuSampleCount();
            final int renderScale = ProbeBridge.getCurrentRenderScalePercent();
            final int waterQuality = ProbeBridge.getCurrentWaterQuality();
            final String waterName = waterQuality == WATER_QUALITY_HIGH ? getString(R.string.water_quality_high) :
                    (waterQuality == WATER_QUALITY_MOBILE ? getString(R.string.water_quality_mobile) :
                            getString(R.string.water_quality_off));
            rtLabTelemetry.setText(samples > 0
                    ? getString(R.string.rt_lab_telemetry,
                            String.format(Locale.US, "%.2f", gpuMs), samples, renderScale, waterName)
                    : getString(R.string.rt_lab_telemetry_warming, renderScale, waterName));
            handler.postDelayed(this, 250L);
        }
    };
    private static final java.util.concurrent.atomic.AtomicLong campaignActivityEpochs=
            new java.util.concurrent.atomic.AtomicLong();
    private final long campaignConfigurationEpoch=campaignActivityEpochs.incrementAndGet();
    private static final String CAMPAIGN_SURFACE_UNAVAILABLE=
            "Saved games are unavailable right now. Please try again.";
    private CampaignMenuState campaignState;
    private boolean campaignMenuVisible, campaignConfigured, campaignLoadedReady, campaignPublicationValid;
    private boolean campaignFromDeath, campaignDeathLoadCommitted, campaignReturnToDeathWhenSettled;
    private long campaignDeathLoadRequest;
    private String campaignDeathMessage;
    private volatile boolean campaignDestroyed;
    private String campaignTestNamespace, campaignLocalMessage;
    private String lastCampaignTestPose = "";
    private int campaignMenuAction=CampaignMenuState.LOAD, campaignAction;
    private long campaignRequest, campaignAcknowledgedToken, campaignAcknowledgedGeneration;
    private long campaignRebaseAttemptToken, campaignRebaseAttemptGeneration, campaignRebaseAttemptRevision;
    private AlertDialog campaignConfirmation;
    private boolean lookoutObjectiveVisible;
    private long lookoutObjectiveEpoch;
    private LookoutObjectiveState lookoutObjectiveState;
    private LinearLayout lookoutObjectivePanel;
    private final Runnable refreshCampaignMenu = new Runnable() {
        @Override public void run() {
            if(campaignDestroyed || !resumed || (!campaignMenuVisible && campaignRequest==0 && !confirmedRetryPending)) return;
            pollCampaignMenu();
            handler.postDelayed(this, 150L);
        }
    };

    private final Runnable refreshEntryMenu = new Runnable() {
        @Override public void run() {
            if (!entryMenuEnabled || !resumed || surfaceRequestGeneration == 0) return;
            if (openingBenchmarkPending()) return; // The separate owner poll cannot complete campaign Play.
            if(campaignMenuVisible) { handler.postDelayed(this,200L); return; }
            if(pollCampaignEndForEntry()) { handler.postDelayed(this,200L); return; }
            final EntryMenuState state;
            try { state = EntryMenuState.decode(ProbeBridge.getEntryMenuState()); }
            catch (RuntimeException | LinkageError unavailable) {
                showEntryMenuFailure("The native entry scene is unavailable.");
                handler.postDelayed(this, 500L);
                return;
            }
            if (state == null || !state.isCurrent(surfaceRequestGeneration)) {
                handler.postDelayed(this, 100L);
                return;
            }
            if (!campaignMenuVisible && entryPlayRequested && state.completedPlay(surfaceRequestGeneration)) {
                entryPlayRequested = false;
                entryMenuEnabled = false;
                handler.removeCallbacks(this);
                try { ProbeBridge.setEntryMenu(false, false, isReducedMotionEnabled(), false,
                        surfaceRequestGeneration); }
                catch (RuntimeException | LinkageError ignored) { /* The current Showcase frame already owns the transition. */ }
                firstMenu = false;
                hideMenu();
                return;
            }
            if (EntryMenuState.shouldResetFailedAttempt(state.phase, entryMenuFailed)) {
                // Reset native play before presenting phase 4. Presentation also marks
                // the failure handled, so doing this afterward would deadlock Retry.
                entryMenuFailed = true;
                entryPlayRequested = false;
                try { ProbeBridge.setEntryMenu(true, entryMenuSidePage, isReducedMotionEnabled(), false,
                        surfaceRequestGeneration); }
                catch (RuntimeException | LinkageError ignored) { /* Keep the failure visible for manual recovery. */ }
            }
            if(startupUiVisible) {
                if(isMenuRuntimeReady()) {showMainMenu(false);return;}
                if(state.phase==EntryMenuState.PHASE_FAILURE) {startupEntryFailed=true;showStartupLoading();}
            }
            updateEntryMenuPresentation(state);
            handler.postDelayed(this, state.phase == EntryMenuState.PHASE_LOADING ? 100L : 200L);
        }
    };

    private final Runnable refreshOpeningBenchmark = new Runnable() {
        @Override public void run() {
            if(!openingBenchmarkPending() || !resumed) return;
            pollOpeningBenchmark();
            if(openingBenchmarkPending()) handler.postDelayed(this,100L);
        }
    };

    @Override
    protected void onCreate(final Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // Consume the explicit diagnostic action before any normal settings, input,
        // campaign worker, entry menu or SurfaceView is configured.
        if (EnvironmentSurveyRequest.isSurvey(getIntent())) {
            environmentSurveyMode = true;
            createEnvironmentSurvey(savedInstanceState);
            return;
        }
        selectOpeningBenchmarkRecovery(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        setContentView(R.layout.activity_main);
        final View hudRoot=findViewById(R.id.root);
        hudRoot.setOnApplyWindowInsetsListener((view,insets) -> {
            view.post(this::applyInterfacePresentation);
            return insets;
        });
        hudRoot.addOnLayoutChangeListener((view,l,t,r,b,ol,ot,or,ob) -> {
            if(r-l!=or-ol || b-t!=ob-ot)view.post(this::applyInterfacePresentation);
        });
        hudRoot.requestApplyInsets();
        lastAppliedConfiguration = new Configuration(getResources().getConfiguration());
        preferences = getSharedPreferences(PREFS, MODE_PRIVATE);
        if (BuildConfig.TEMPORAL_UPSCALING) {
            ProbeBridge.setTemporalReconstructionForLaunch(
                    GraphicsPreferences.temporalForLaunch(preferences, getIntent(), BuildConfig.DEBUG));
        }
        if (!openingBenchmarkRecoveryLaunch) {
            publishChapterVoicePreference();
            applyCombatTeachingOptions(CombatTeachingPreferences.read(preferences));
        }
        rtLabUnlocked = preferences.getBoolean(PREF_RT_LAB_UNLOCKED, false);
        vibrator = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if(!openingBenchmarkRecoveryLaunch)ProbeBridge.resetRtSceneTuning();
        graphicsConfirmed = GraphicsPreferences.confirmed(preferences);
        graphicsRecovering = !openingBenchmarkRecoveryLaunch && GraphicsPreferences.hasPending(preferences);
        if (graphicsRecovering) {
            final GraphicsPreferences.Values retained = GraphicsPreferences.retainedCandidate(preferences);
            graphicsRecoveryNotice = "An unconfirmed graphics change was interrupted. Restoring " + graphicsConfirmed.scale +
                    "% / water " + waterName(graphicsConfirmed.water) + ". Retained request: " + retained.scale +
                    "% / water " + waterName(retained.water) + "; it has not been confirmed.";
        }
        if(!openingBenchmarkRecoveryLaunch) {
            setNativeGraphics(graphicsConfirmed);
            if (!consumeBenchmarkAutomationIntent(getIntent(), true)) consumeDebugAutomationIntent(getIntent());
        }

        surfaceView = findViewById(R.id.scene_surface);
        if (bellwetherBenchmarkTrackLaunch) surfaceView.getHolder().setFixedSize(1280, 720);
        surfaceView.setHapticFeedbackEnabled(true);
        menuScrim = findViewById(R.id.menu_scrim);
        diagnosticsPanel = findViewById(R.id.diagnostics_panel);
        reportTextView = findViewById(R.id.report_text);
        findViewById(R.id.compatibility_report).setOnClickListener(view -> showCompatibilityReport());
        rtStatus = findViewById(R.id.rt_status);
        developerOverlay = findViewById(R.id.developer_overlay);
        menuButton = findViewById(R.id.menu_button);
        attackButton = findViewById(R.id.attack_button);
        parryButton = findViewById(R.id.parry_button);
        dodgeButton = findViewById(R.id.dodge_button);
        runButton = findViewById(R.id.run_button);
        crouchButton = findViewById(R.id.crouch_button);
        crouchButton.setVisibility(View.GONE);
        runButton.setVisibility(View.GONE);
        interactButton = findViewById(R.id.interact_button);
        toggleHeldLightPoseButton = findViewById(R.id.toggle_held_light_pose_button);
        vitalityStatus = findViewById(R.id.vitality_status);
        bindHealingFlaskHud();
        controllerPrompt = findViewById(R.id.controller_prompt);
        combatTeachingPrompt = findViewById(R.id.combat_teaching_prompt);
        appRoot = findViewById(R.id.root);
        createChapterDialogueOverlay();
        createKitCompassHud();
        inputManager = (InputManager)getSystemService(Context.INPUT_SERVICE);
        if (inputManager != null) inputManager.registerInputDeviceListener(controllerDevices, handler);
        keeperRevealTitle = findViewById(R.id.keeper_reveal_title);
        final Button diagnosticsBack = findViewById(R.id.diagnostics_back);

        styleActionButton(menuButton, 0xCC1A1713, 0xFFFFD28A);
        styleActionButton(attackButton, 0xDD5B210D, 0xFFFFE0A3);
        styleActionButton(parryButton, 0xDD263B42, 0xFFE5F7FF);
        styleActionButton(interactButton, 0xDD5C4216, 0xFFFFE5A8);
        styleActionButton(runButton, 0xDD5C4216, 0xFFFFE5A8);
        styleActionButton(crouchButton, 0xDD5C4216, 0xFFFFE5A8);
        styleActionButton(toggleHeldLightPoseButton, 0xDD173E34, 0xFFE2FFF0);
        applyInterfacePresentation();
        findViewById(R.id.root).setOnApplyWindowInsetsListener((view,insets) -> {
            if(menuVisible) applyInterfacePresentation(); // Never move an action under a held finger.
            reflowChapterDialoguePlacement();
            return insets;
        });
        appRoot.addOnLayoutChangeListener((view, left, top, right, bottom,
                oldLeft, oldTop, oldRight, oldBottom) -> reflowChapterDialoguePlacement());
        styleActionButton(diagnosticsBack, 0xCC211B15, 0xFFFFD28A);
        menuButton.setContentDescription(getString(R.string.pause_menu));
        attackButton.setContentDescription(getString(R.string.swing));
        parryButton.setContentDescription(getString(R.string.parry_accessibility));
        dodgeButton.setContentDescription(getString(R.string.dodge));
        interactButton.setContentDescription(getString(R.string.interact));
        toggleHeldLightPoseButton.setContentDescription(getString(R.string.lower_lantern));
        updateVitalityHud(3, 3);
        rtStatus.setOnClickListener(view -> {
            if(benchmarkRunning || openingBenchmarkPending()) {
                toggleBenchmarkProgressDetails();
            } else showDiagnostics(false);
        });
        if (isDebuggableApp()) {
            rtStatus.setOnLongClickListener(view -> {
                developerOverlayVisible = !developerOverlayVisible;
                if (!developerOverlayVisible) developerOverlay.setVisibility(View.GONE);
                return true;
            });
            registerDebugRetryReceiver();
        }

        if(!openingBenchmarkRecoveryRejected) {
            initialiseAudio();
            musicPlayback = new HordeMusicPlayback(this, musicVolumePercent());
            musicPlayback.setOnFocusChanged(() -> {
            if (!isMusicAudioFocusGranted()) {
                if (menuAmbience != null) menuAmbience.stop();
                stopChapterAmbience();
                stopKitAnkleFoley();
                stopPrivateLichRevivalAudio();
            }
            });
            handler.post(menuAmbienceFrame);
        }
        menuButton.setOnClickListener(view -> {
            playSound("menu_toggle", 0.20f);
            showMainMenu(false);
        });
        configureGameplayActionButtons();
        diagnosticsBack.setOnClickListener(view -> {
            playSound("ui_back", 0.18f);
            diagnosticsVisible = false;
            diagnosticsPanel.setVisibility(View.GONE);
            showMainMenu(false);
        });

        configureTouchControls();
        recoverOpeningBenchmarkClient(); // Views exist; decide identity before any holder/start mutation.
        entryMenuEnabled = openingBenchmarkRecoveryLaunch || shouldUseEntryMenu(true);
        if (entryMenuEnabled && !openingBenchmarkRecoveryRejected) {
            entryMenuSidePage = false;
            try { ProbeBridge.setEntryMenu(true, false, isReducedMotionEnabled(), false, 0); }
            catch (RuntimeException | LinkageError unavailable) { /* Report through the entry screen after views exist. */ }
        }
        configureSurface();
        enableLivePlaytestLink(getIntent());
        openingBenchmarkRecoveryStoragePending=openingBenchmarkPending();
        if(!openingBenchmarkPending() && !openingBenchmarkRecoveryRejected)configureCampaignStorage();
        if(!openingBenchmarkRecoveryLaunch)collectInitialDiagnostics();
        showMainMenu(true);
        handler.post(runtimePoll);
        scheduleStartupUpdateCheck();
    }

    private void createEnvironmentSurvey(Bundle restored) {
        environmentSurveyRequest = EnvironmentSurveyRequest.parse(getIntent(), BuildConfig.DEBUG, restored == null);
        if (environmentSurveyRequest == null) {
            Log.e("HordeEnvironmentSurvey", "Rejected survey: Debug cold start and closed typed request required");
            environmentSurveyFinishing = true;
            finishAndRemoveTask();
            return;
        }
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        try {
            // Reading confirmed quality does not begin/recover/commit a preference transaction.
            final GraphicsPreferences.Values quality = GraphicsPreferences.confirmed(getSharedPreferences(PREFS, MODE_PRIVATE));
            stageRuntimeAssetCache();
            final boolean keeper=environmentSurveyRequest.keeperMist;
            if (keeper && quality.scale!=40) {finishEnvironmentSurvey(3);return;}
            final boolean configured=keeper ? ProbeBridge.configureKeeperMistFixture(environmentSurveyRequest.requestId,
                    quality.scale,quality.water,quality.fire,quality.cap,quality.glassEnabled,quality.shadow,
                    environmentSurveyRequest.mistEnabled,quality.dust) :
                ProbeBridge.configureEnvironmentSurvey(environmentSurveyRequest.requestId,
                    environmentSurveyRequest.waterDisabled, quality.scale, quality.water, quality.fire,
                    quality.cap, quality.glassEnabled, quality.shadow, quality.mistEnabled, quality.dust);
            if (!configured) {finishEnvironmentSurvey(3);return;}
            environmentSurveyStartedAt = SystemClock.elapsedRealtime();
            surfaceView = new SurfaceView(this);
            setContentView(surfaceView);
            surfaceView.getHolder().addCallback(new SurfaceHolder.Callback() {
                @Override public void surfaceCreated(SurfaceHolder holder) {
                    if (environmentSurveyFinishing) return;
                    currentSurface = holder.getSurface();
                    surfaceAvailable = true;
                    startEnvironmentSurveySurface();
                }
                @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                    // Native owns the immutable survey camera and actual swapchain extent.
                }
                @Override public void surfaceDestroyed(SurfaceHolder holder) {
                    surfaceAvailable = false;
                    currentSurface = null;
                    if (!environmentSurveyFinishing) finishEnvironmentSurvey(3);
                    stopEnvironmentSurveySurface();
                }
            });
            handler.post(environmentSurveyPoll);
        } catch (RuntimeException | LinkageError failure) {
            Log.e("HordeEnvironmentSurvey", "Survey configuration failed", failure);
            finishEnvironmentSurvey(3);
        }
    }

    private void startEnvironmentSurveySurface() {
        if (environmentSurveyFinishing || !resumed || !surfaceAvailable ||
                currentSurface == null || surfaceRequestGeneration != 0) return;
        try {
            surfaceRequestGeneration = ProbeBridge.startEnvironmentSurveySurface(currentSurface,
                    getFilesDir().getAbsolutePath(), environmentSurveyRequest.requestId);
            if (surfaceRequestGeneration == 0) finishEnvironmentSurvey(3);
        } catch (RuntimeException | LinkageError failure) {
            Log.e("HordeEnvironmentSurvey", "Survey surface failed", failure);
            finishEnvironmentSurvey(3);
        }
    }

    private void stopEnvironmentSurveySurface() {
        final long generation = surfaceRequestGeneration;
        surfaceRequestGeneration = 0;
        if (generation == 0) return;
        try { ProbeBridge.stopEnvironmentSurveySurface(generation); }
        catch (RuntimeException | LinkageError failure) { Log.e("HordeEnvironmentSurvey", "Survey retirement failed", failure); }
    }

    private final Runnable environmentSurveyPoll = new Runnable() {
        @Override public void run() {
            if (environmentSurveyFinishing || environmentSurveyRequest == null) return;
            int phase = 3;
            try {
                final long[] status = ProbeBridge.getEnvironmentSurveyStatus();
                if (status != null && status.length > 0 && status[0] >= 0 && status[0] <= 3) phase = (int)status[0];
            } catch (RuntimeException | LinkageError unavailable) { /* Record unavailable as failed. */ }
            if (phase == 2 || phase == 3 || SystemClock.elapsedRealtime() - environmentSurveyStartedAt > 180000L) {
                finishEnvironmentSurvey(phase == 2 ? 2 : 3);
                return;
            }
            handler.postDelayed(this, 200L);
        }
    };

    private void finishEnvironmentSurvey(final int phase) {
        if (environmentSurveyFinishing) return;
        environmentSurveyFinishing = true; // Never rearm after interruption or export failure.
        handler.removeCallbacks(environmentSurveyPoll);
        if (phase != 2) {
            try { ProbeBridge.cancelEnvironmentSurvey(); }
            catch (RuntimeException | LinkageError unavailable) { /* Export retains missing/failed evidence. */ }
        }
        stopEnvironmentSurveySurface();
        if (environmentSurveyRequest == null) { finishAndRemoveTask(); return; }
        final EnvironmentSurveyRequest request = environmentSurveyRequest;
        final File reports = new File(getFilesDir(), REPORT_DIRECTORY);
        final File external = getExternalFilesDir(null);
        final Thread export = new Thread(() -> {
            try {
                // Stop is asynchronous. Lifecycle cancellation must not race a
                // native image write or the failed manifest published at retirement.
                final int terminalPhase = EnvironmentSurveyTerminalAwait.await(
                        ProbeBridge::getEnvironmentSurveyStatus, SystemClock::elapsedRealtime,
                        Thread::sleep, EnvironmentSurveyTerminalAwait.MAX_WAIT_MILLIS);
                if(request.keeperMist) {
                    // Host pulls request-scoped native evidence after proven retirement.
                    // Do not run the unrelated river-image exporter or open campaign storage.
                    Log.i("HordeEnvironmentSurvey", "Keeper fixture terminal phase="+terminalPhase+" id="+request.requestId);
                } else {
                final EnvironmentSurveyExport.Result result = EnvironmentSurveyExport.export(
                        reports, external, request.requestId, request.waterDisabled, terminalPhase);
                Log.i("HordeEnvironmentSurvey", "Export successful=" + result.successful + " directory=" + result.directory + " detail=" + result.detail);
                }
            } catch (Exception failure) {
                Log.e("HordeEnvironmentSurvey", "Survey export failed; existing evidence was preserved", failure);
            } finally { handler.post(() -> finishAndRemoveTask()); }
        }, "HordeEnvironmentSurveyExport");
        export.setDaemon(true);
        export.start();
    }

    private void configureCampaignStorage() {
        final String requested=getIntent()==null ? null : getIntent().getStringExtra("campaign_test_namespace");
        campaignTestNamespace=CampaignMenuState.testNamespace(BuildConfig.DEBUG, requested);
        if(BuildConfig.DEBUG && requested!=null && campaignTestNamespace==null) {
            campaignLocalMessage="Invalid test save namespace. Save storage has not been opened.";
            return; // A malformed test launch must never fall back to owner records.
        }
        final File directory=campaignTestNamespace==null ? new File(getFilesDir(), "campaign-v1") :
                new File(new File(getFilesDir(), "campaign-tests"), campaignTestNamespace);
        final Thread preparation=new Thread(() -> {
            boolean ready=false;
            try {
                if(!campaignDestroyed) ready=directory.isDirectory() || directory.mkdirs();
            } catch(RuntimeException unavailable) { /* Honest unavailable state below. */ }
            final boolean prepared=ready;
            handler.post(() -> completeCampaignConfiguration(directory.getAbsolutePath(),prepared));
        }, "HordeCampaignDirectory");
        preparation.setDaemon(true);
        preparation.start();
    }

    private void completeCampaignConfiguration(String directory,boolean prepared) {
        // Metadata-only native admission runs on UI, after BOTH lifetime and newer-Activity checks.
        if(campaignDestroyed || campaignActivityEpochs.get()!=campaignConfigurationEpoch) return;
        boolean configured=false;
        try { if(prepared) configured=ProbeBridge.configureCampaign(directory); }
        catch(RuntimeException | LinkageError unavailable) { /* Keep unavailable visible, without retrying another root. */ }
        campaignConfigured=configured;
        campaignLocalMessage=configured ? null : "Your saves could not be opened.";
        if(campaignMenuVisible) {
            if(configured) sendCampaignRequest(CampaignMenuState.REFRESH,0,0);
            else renderCampaignMenu();
        }
    }

    /** Only the existing closed runtime cache roster; no reports, settings or save storage. */
    private boolean[] stageRuntimeAssetCache() {
            final boolean skeletonStaged = stageAsset(SKELETON_ASSET, SKELETON_FILE);
            if((BuildConfig.PRIVATE_REVIVAL || BuildConfig.SHIPPING17_CONTENT) && (!stageAsset("private_revival/skeleton.glb","private_revival/skeleton.glb") ||
                !stageAsset("private_revival/lich_revival.wav","debug_audio/lich_revival.wav") ||
                PrivateLichRevivalAudio.validatePinnedFile(new File(getFilesDir(),"private_revival/skeleton.glb"),31672176L,
                    "800632b9b1dbe53bd4f6508a6d167e52e940c6bdb4e902af752429e96d7fe259")!=null ||
                PrivateLichRevivalAudio.validate(getFilesDir())!=null))
                throw new IllegalStateException("Pinned private revival assets failed staging or identity verification.");
            if((BuildConfig.FLASK_CANDIDATE || BuildConfig.SHIPPING17_CONTENT) && (!stageAsset("private_flask/player.glb","private_flask/player.glb") ||
                PrivateLichRevivalAudio.validatePinnedFile(new File(getFilesDir(),"private_flask/player.glb"),2719368L,
                    "56d97faeb0595a625282c3798bc40b49d7ffedd9598e2d99fd8a186acf15f014")!=null))
                throw new IllegalStateException("Pinned flask native binding failed staging or identity verification.");
            if (BuildConfig.BELLWETHER_RESIDENT_CANDIDATE) {
                if (BuildConfig.BELLWETHER_COMBINED_RESIDENTS) {
                    final String[] residents = BuildConfig.BELLWETHER_RELIC_DEALER_CANDIDATE
                            ? new String[] {"tavern-keeper", "record-keeper", "artificer", "salvager", "relic-dealer"}
                            : new String[] {"tavern-keeper", "record-keeper", "artificer", "salvager"};
                    for (String resident : residents) {
                        final String prefix = "private_bellwether/" + resident + "/";
                        for (String asset : new String[] {
                                "asset.manifest.json", "resident.glb",
                                "base-color.android.ktx2", "normal.android.ktx2", "orm.android.ktx2"
                        }) {
                            final String path = prefix + asset;
                            if (!stageAsset(path, path))
                                throw new IllegalStateException("Bellwether resident asset could not be staged: " + path);
                        }
                    }
                } else {
                    final String specialist = BuildConfig.BELLWETHER_RELIC_DEALER_CANDIDATE ? "relic-dealer/" :
                            BuildConfig.BELLWETHER_SALVAGER_CANDIDATE ? "salvager/" :
                            (BuildConfig.BELLWETHER_ARTIFICER_CANDIDATE ? "artificer/" : "record-keeper/");
                    for (String asset : new String[] {
                            "tavern-keeper/asset.manifest.json", "tavern-keeper/resident.glb",
                            specialist + "asset.manifest.json", specialist + "resident.glb",
                            specialist + "base-color.android.ktx2", specialist + "normal.android.ktx2",
                            specialist + "orm.android.ktx2"
                    }) {
                        final String path = "private_bellwether/" + asset;
                        if (!stageAsset(path, path))
                            throw new IllegalStateException("Bellwether Debug could not stage " + asset);
                    }
                    if (BuildConfig.BELLWETHER_TEXTURED_TAVERN_KEEPER) {
                        for (String map : new String[] {"base-color", "normal", "orm"}) {
                            final String path = "private_bellwether/tavern-keeper/" + map + ".android.ktx2";
                            if (!stageAsset(path, path))
                                throw new IllegalStateException("Bellwether Debug could not stage " + path);
                        }
                    }
                }
            }
            final boolean lichStaged = stageAsset(LICH_ASSET, LICH_FILE);
            final boolean materialsStaged = stageAsset("textures/polyhaven/mobile_1k/diff-array-512-astc6x6.ktx2", "diff-array-512-astc6x6.ktx2")
                    && stageAsset("textures/polyhaven/mobile_1k/normal-array-512-astc4x4.ktx2", "normal-array-512-astc4x4.ktx2")
                    && stageAsset("textures/polyhaven/mobile_1k/arm-array-512-astc6x6.ktx2", "arm-array-512-astc6x6.ktx2")
                    && stageAsset("textures/meshy/lich_placeholder_v01/base-color-2048-astc6x6.ktx2", "base-color-2048-astc6x6.ktx2")
                    && stageAsset("textures/meshy/lich_placeholder_v01/emissive-2048-astc6x6.ktx2", "emissive-2048-astc6x6.ktx2");
            if (!stageAsset("textures/environment/runtime/night-storm.android.ktx2", "night-storm.android.ktx2") ||
                    !stageAsset("textures/environment/runtime/asset.manifest.json", "textures/environment/runtime/asset.manifest.json"))
                throw new IllegalStateException("Required native environment runtime assets could not be staged.");
            final boolean heldItemsStaged =
                    stageAsset("models/weapons/runtime/asset.manifest.json", "models/weapons/runtime/asset.manifest.json")
                    && stageAsset("models/weapons/runtime/gothic-arming-sword-rh-lod0.runtime.glb", "models/weapons/runtime/gothic-arming-sword-rh-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/asset.manifest.json", "models/props/runtime/asset.manifest.json")
                    && stageAsset("models/props/runtime/gothic-hand-torch-lod0.runtime.glb", "models/props/runtime/gothic-hand-torch-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/player-rag-torch/asset.manifest.json", "models/props/runtime/player-rag-torch/asset.manifest.json")
                    && stageAsset("models/props/runtime/player-rag-torch/rag-torch-player-lod0.runtime.glb", "models/props/runtime/player-rag-torch/rag-torch-player-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/player-sword-scabbard/asset.manifest.json", "models/props/runtime/player-sword-scabbard/asset.manifest.json")
                    && stageAsset("models/props/runtime/player-sword-scabbard/player-sword-scabbard-lod0.runtime.glb", "models/props/runtime/player-sword-scabbard/player-sword-scabbard-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/player-sword-scabbard/processing-receipt.json", "models/props/runtime/player-sword-scabbard/processing-receipt.json")
                    && stageAsset("models/props/runtime/dielectric-fixture/asset.manifest.json", "models/props/runtime/dielectric-fixture/asset.manifest.json")
                    && stageAsset("models/props/runtime/dielectric-fixture/closed-glass-lod0.runtime.glb", "models/props/runtime/dielectric-fixture/closed-glass-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/gothic-chest-base/asset.manifest.json", "models/props/runtime/gothic-chest-base/asset.manifest.json")
                    && stageAsset("models/props/runtime/gothic-chest-base/gothic-chest-base-lod0.runtime.glb", "models/props/runtime/gothic-chest-base/gothic-chest-base-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/gothic-chest-lid/asset.manifest.json", "models/props/runtime/gothic-chest-lid/asset.manifest.json")
                    && stageAsset("models/props/runtime/gothic-chest-lid/gothic-chest-lid-lod0.runtime.glb", "models/props/runtime/gothic-chest-lid/gothic-chest-lid-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/reward-lantern-ring/asset.manifest.json", "models/props/runtime/reward-lantern-ring/asset.manifest.json")
                    && stageAsset("models/props/runtime/reward-lantern-ring/reward-lantern-ring-lod0.runtime.glb", "models/props/runtime/reward-lantern-ring/reward-lantern-ring-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/reward-lantern-body/asset.manifest.json", "models/props/runtime/reward-lantern-body/asset.manifest.json")
                    && stageAsset("models/props/runtime/reward-lantern-body/reward-lantern-body-lod0.runtime.glb", "models/props/runtime/reward-lantern-body/reward-lantern-body-lod0.runtime.glb")
                    && stageAsset("models/props/runtime/attack-warning-ring-v1/asset.manifest.json", "models/props/runtime/attack-warning-ring-v1/asset.manifest.json")
                    && stageAsset("models/props/runtime/attack-warning-ring-v1/attack-warning-ring-v1.runtime.glb", "models/props/runtime/attack-warning-ring-v1/attack-warning-ring-v1.runtime.glb")
                    && stageAsset("models/props/runtime/healing-flask-v1/asset.manifest.json", "models/props/runtime/healing-flask-v1/asset.manifest.json")
                    && stageAsset("models/props/runtime/healing-flask-v1/healing-flask-v1.runtime.glb", "models/props/runtime/healing-flask-v1/healing-flask-v1.runtime.glb")
                    && stageAsset("models/player/runtime/asset.manifest.json", "models/player/runtime/asset.manifest.json")
                    && stageAsset("models/player/runtime/clip-manifest.json", "models/player/runtime/clip-manifest.json")
                    && stageAsset("models/player/runtime/gothic-traveller-lod0.runtime.glb", "models/player/runtime/gothic-traveller-lod0.runtime.glb")
                    && stageAsset("models/player/viewmodel/runtime/asset.manifest.json", "models/player/viewmodel/runtime/asset.manifest.json")
                    && stageAsset("models/player/viewmodel/runtime/gothic-traveller-viewmodel.runtime.glb", "models/player/viewmodel/runtime/gothic-traveller-viewmodel.runtime.glb")
                    && stageAsset("textures/props/runtime/asset.manifest.json", "textures/props/runtime/asset.manifest.json")
                    && stageAsset("textures/props/runtime/base-color.android.ktx2", "textures/props/runtime/base-color.android.ktx2")
                    && stageAsset("textures/props/runtime/normal.android.ktx2", "textures/props/runtime/normal.android.ktx2")
                    && stageAsset("textures/props/runtime/orm.android.ktx2", "textures/props/runtime/orm.android.ktx2")
                    && stageAsset("textures/props/runtime/emissive.android.ktx2", "textures/props/runtime/emissive.android.ktx2");
            if (!heldItemsStaged) throw new IllegalStateException("Required production held-item/player assets could not be staged.");
            final boolean collapseStaged = stageAsset("models/world/runtime/collapsed-entry/asset.manifest.json",
                    "models/world/runtime/collapsed-entry/asset.manifest.json") &&
                    stageAsset("models/world/runtime/collapsed-entry/collapsed-entry-lod0.runtime.glb",
                    "models/world/runtime/collapsed-entry/collapsed-entry-lod0.runtime.glb");
            if (!collapseStaged) throw new IllegalStateException("Required collapsed-entry runtime assets could not be staged.");
            final boolean chapterEntryStaged =
                    stageAsset("models/world/runtime/chapter-entry-return-v1/asset.manifest.json",
                            "models/world/runtime/chapter-entry-return-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/chapter-entry-return-v1/collapsed-entry-lod0.runtime.glb",
                            "models/world/runtime/chapter-entry-return-v1/collapsed-entry-lod0.runtime.glb");
            if (!chapterEntryStaged) throw new IllegalStateException("Required chapter-entry runtime assets could not be staged.");
            final boolean chapterTerrainStaged =
                    stageAsset("models/world/runtime/chapter-terrain-v1/asset.manifest.json", "models/world/runtime/chapter-terrain-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/chapter-terrain-v1/chapter-terrain-lod0.runtime.glb", "models/world/runtime/chapter-terrain-v1/chapter-terrain-lod0.runtime.glb") &&
                    stageAsset("textures/props/runtime/chapter-terrain/base-color.android.ktx2", "textures/props/runtime/chapter-terrain/base-color.android.ktx2") &&
                    stageAsset("textures/props/runtime/chapter-terrain/normal.android.ktx2", "textures/props/runtime/chapter-terrain/normal.android.ktx2") &&
                    stageAsset("textures/props/runtime/chapter-terrain/orm.android.ktx2", "textures/props/runtime/chapter-terrain/orm.android.ktx2") &&
                    stageAsset("textures/props/runtime/bellwether-roof-v1/base-color.android.ktx2", "textures/props/runtime/bellwether-roof-v1/base-color.android.ktx2") &&
                    stageAsset("textures/props/runtime/bellwether-roof-v1/normal.android.ktx2", "textures/props/runtime/bellwether-roof-v1/normal.android.ktx2") &&
                    stageAsset("textures/props/runtime/bellwether-roof-v1/orm.android.ktx2", "textures/props/runtime/bellwether-roof-v1/orm.android.ktx2") &&
                    stageAsset("models/characters/runtime/kit-warden-v1/asset.manifest.json", "models/characters/runtime/kit-warden-v1/asset.manifest.json") &&
                    stageAsset("models/characters/runtime/kit-warden-v1/kit-warden-turn.runtime.glb", "models/characters/runtime/kit-warden-v1/kit-warden-turn.runtime.glb") &&
                    stageAsset("textures/characters/runtime/kit-warden-v1/base-color.android.ktx2", "textures/characters/runtime/kit-warden-v1/base-color.android.ktx2") &&
                    stageAsset("textures/characters/runtime/kit-warden-v1/normal.android.ktx2", "textures/characters/runtime/kit-warden-v1/normal.android.ktx2") &&
                    stageAsset("textures/characters/runtime/kit-warden-v1/orm.android.ktx2", "textures/characters/runtime/kit-warden-v1/orm.android.ktx2") &&
                    stageAsset("textures/characters/runtime/kit-warden-v1/emissive.android.ktx2", "textures/characters/runtime/kit-warden-v1/emissive.android.ktx2");
            if (!chapterTerrainStaged) throw new IllegalStateException("Required authored terrain assets could not be staged.");
            final boolean forestTreesStaged =
                    stageAsset("models/world/runtime/forest-tree-pair-v1/asset.manifest.json", "models/world/runtime/forest-tree-pair-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/forest-tree-pair-v1/runtime-roster.json", "models/world/runtime/forest-tree-pair-v1/runtime-roster.json") &&
                    stageAsset("models/world/runtime/forest-tree-pair-v1/horde-irregular-pine-v1-lod1.glb", "models/world/runtime/forest-tree-pair-v1/horde-irregular-pine-v1-lod1.glb") &&
                    stageAsset("models/world/runtime/forest-tree-pair-v1/horde-upright-alder-v1-lod1.glb", "models/world/runtime/forest-tree-pair-v1/horde-upright-alder-v1-lod1.glb");
            if (!forestTreesStaged) throw new IllegalStateException("Required forest tree-pair runtime assets could not be staged.");
            final boolean tombDressingStaged =
                    stageAsset("models/world/runtime/tomb-dressing-v01/tomb-niche-rect/asset.manifest.json", "models/world/runtime/tomb-dressing-v01/tomb-niche-rect/asset.manifest.json") &&
                    stageAsset("models/world/runtime/tomb-dressing-v01/tomb-niche-rect/candidate-receipt.json", "models/world/runtime/tomb-dressing-v01/tomb-niche-rect/candidate-receipt.json") &&
                    stageAsset("models/world/runtime/tomb-dressing-v01/tomb-niche-rect/tomb-niche-rect-lod0.runtime.glb", "models/world/runtime/tomb-dressing-v01/tomb-niche-rect/tomb-niche-rect-lod0.runtime.glb") &&
                    stageAsset("models/world/runtime/tomb-dressing-v01/tomb-niche-arched/asset.manifest.json", "models/world/runtime/tomb-dressing-v01/tomb-niche-arched/asset.manifest.json") &&
                    stageAsset("models/world/runtime/tomb-dressing-v01/tomb-niche-arched/candidate-receipt.json", "models/world/runtime/tomb-dressing-v01/tomb-niche-arched/candidate-receipt.json") &&
                    stageAsset("models/world/runtime/tomb-dressing-v01/tomb-niche-arched/tomb-niche-arched-lod0.runtime.glb", "models/world/runtime/tomb-dressing-v01/tomb-niche-arched/tomb-niche-arched-lod0.runtime.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/femur/tomb-femur-lod0.runtime.glb", "models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/femur/tomb-femur-lod0.runtime.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/humerus/tomb-humerus-lod0.runtime.glb", "models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/humerus/tomb-humerus-lod0.runtime.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/skull-jaw/tomb-skull-jaw-lod0.runtime.glb", "models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/skull-jaw/tomb-skull-jaw-lod0.runtime.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/derivation-receipt.json", "models/world/runtime/prepared-funerary-v01/t02-native-import-candidates/derivation-receipt.json") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_candle_stub_1.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_candle_stub_1.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_candle_stub_2.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_candle_stub_2.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_candle_stub_3.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_candle_stub_3.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_displaced_lid.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_displaced_lid.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_offering_bowl.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_offering_bowl.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_urn_broken_base.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_urn_broken_base.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_urn_rim_shard.glb", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/t03_urn_rim_shard.glb") &&
                    stageAsset("models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/derivation-receipt.json", "models/world/runtime/prepared-funerary-v01/t03-native-import-candidates/derivation-receipt.json");
            if (!tombDressingStaged) throw new IllegalStateException("Required tomb dressing runtime assets could not be staged.");
            final boolean chapterDressingStaged =
                    stageAsset("models/world/runtime/grave-markers-r03/grave-marker-damaged.manifest.json", "models/world/runtime/grave-markers-r03/grave-marker-damaged.manifest.json") &&
                    stageAsset("models/world/runtime/grave-markers-r03/grave-marker-damaged.runtime.glb", "models/world/runtime/grave-markers-r03/grave-marker-damaged.runtime.glb") &&
                    stageAsset("models/world/runtime/grave-markers-r03/grave-marker-round.manifest.json", "models/world/runtime/grave-markers-r03/grave-marker-round.manifest.json") &&
                    stageAsset("models/world/runtime/grave-markers-r03/grave-marker-round.runtime.glb", "models/world/runtime/grave-markers-r03/grave-marker-round.runtime.glb") &&
                    stageAsset("models/world/runtime/forest-rocks-v1/asset.manifest.json", "models/world/runtime/forest-rocks-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/forest-road-clue-v1/asset.manifest.json", "models/world/runtime/forest-road-clue-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/forest-road-clue-v1/horde-road-kerb.glb", "models/world/runtime/forest-road-clue-v1/horde-road-kerb.glb") &&
                    stageAsset("models/world/runtime/forest-road-clue-v1/horde-road-waystone.glb", "models/world/runtime/forest-road-clue-v1/horde-road-waystone.glb") &&
                    stageAsset("models/world/runtime/forest-deadwood-v1/asset.manifest.json", "models/world/runtime/forest-deadwood-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/forest-deadwood-v1/horde-fallen-log.glb", "models/world/runtime/forest-deadwood-v1/horde-fallen-log.glb") &&
                    stageAsset("models/world/runtime/forest-deadwood-v1/horde-root-tangle.glb", "models/world/runtime/forest-deadwood-v1/horde-root-tangle.glb") &&
                    stageAsset("models/world/runtime/forest-deadwood-v1/horde-gnarled-stump.glb", "models/world/runtime/forest-deadwood-v1/horde-gnarled-stump.glb") &&
                    stageAsset("models/world/runtime/forest-deadwood-v1/horde-dead-snag-lod2.glb", "models/world/runtime/forest-deadwood-v1/horde-dead-snag-lod2.glb") &&
                    stageAsset("models/world/runtime/forest-rocks-v1/horde-rock-low_boulder.glb", "models/world/runtime/forest-rocks-v1/horde-rock-low_boulder.glb") &&
                    stageAsset("models/world/runtime/forest-rocks-v1/horde-rock-split_shelf.glb", "models/world/runtime/forest-rocks-v1/horde-rock-split_shelf.glb") &&
                    stageAsset("models/world/runtime/forest-rocks-v1/horde-rock-upright_crag.glb", "models/world/runtime/forest-rocks-v1/horde-rock-upright_crag.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/asset.manifest.json", "models/world/runtime/bellwether-tavern-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/bellwether-tavern-v1.glb", "models/world/runtime/bellwether-tavern-v1/bellwether-tavern-v1.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.manifest.json", "models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.glb", "models/world/runtime/bellwether-tavern-v1/town-prop-contact-proxies.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/privy-rag.manifest.json", "models/world/runtime/bellwether-tavern-v1/privy-rag.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/privy-rag.glb", "models/world/runtime/bellwether-tavern-v1/privy-rag.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/road-silver.manifest.json", "models/world/runtime/bellwether-tavern-v1/road-silver.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/road-silver.glb", "models/world/runtime/bellwether-tavern-v1/road-silver.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/stock-heads.manifest.json", "models/world/runtime/bellwether-tavern-v1/stock-heads.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/stock-heads.glb", "models/world/runtime/bellwether-tavern-v1/stock-heads.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/garden-crops.manifest.json", "models/world/runtime/bellwether-tavern-v1/garden-crops.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/garden-crops.glb", "models/world/runtime/bellwether-tavern-v1/garden-crops.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/window.manifest.json", "models/world/runtime/bellwether-tavern-v1/window.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/bellwether-window.glb", "models/world/runtime/bellwether-tavern-v1/bellwether-window.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod0.manifest.json", "models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod0.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod0.glb", "models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod0.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod1.manifest.json", "models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod1.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod1.glb", "models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod1.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod2.manifest.json", "models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod2.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod2.glb", "models/world/runtime/bellwether-tavern-v1/tavern-furniture-lod2.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/wayside-archive-cover.manifest.json", "models/world/runtime/bellwether-tavern-v1/wayside-archive-cover.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/wayside-archive-cover.glb", "models/world/runtime/bellwether-tavern-v1/wayside-archive-cover.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/wayside-road-register.manifest.json", "models/world/runtime/bellwether-tavern-v1/wayside-road-register.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/wayside-road-register.glb", "models/world/runtime/bellwether-tavern-v1/wayside-road-register.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/south-door.manifest.json", "models/world/runtime/bellwether-tavern-v1/south-door.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/bellwether-south-door.glb", "models/world/runtime/bellwether-tavern-v1/bellwether-south-door.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/mill-bench-drive.glb", "models/world/runtime/bellwether-tavern-v1/mill-bench-drive.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/mill-bench-drive.manifest.json", "models/world/runtime/bellwether-tavern-v1/mill-bench-drive.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/mill-waterwheel.glb", "models/world/runtime/bellwether-tavern-v1/mill-waterwheel.glb") &&
                    stageAsset("models/world/runtime/bellwether-tavern-v1/mill-waterwheel.manifest.json", "models/world/runtime/bellwether-tavern-v1/mill-waterwheel.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-loose-road-stone-v1/asset.manifest.json", "models/world/runtime/bellwether-loose-road-stone-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/bellwether-loose-road-stone-v1/loose-road-stone.glb", "models/world/runtime/bellwether-loose-road-stone-v1/loose-road-stone.glb") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/alder-far.glb", "models/world/runtime/forest-surroundings-v1/alder-far.glb") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/alder-middle.glb", "models/world/runtime/forest-surroundings-v1/alder-middle.glb") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/asset.manifest.json", "models/world/runtime/forest-surroundings-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/boundary-panel.glb", "models/world/runtime/forest-surroundings-v1/boundary-panel.glb") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/pine-far.glb", "models/world/runtime/forest-surroundings-v1/pine-far.glb") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/pine-middle.glb", "models/world/runtime/forest-surroundings-v1/pine-middle.glb") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/runtime-roster.json", "models/world/runtime/forest-surroundings-v1/runtime-roster.json") &&
                    stageAsset("models/world/runtime/forest-surroundings-v1/woodland-low-fern.glb", "models/world/runtime/forest-surroundings-v1/woodland-low-fern.glb") &&
                    stageAsset("models/world/runtime/forest-understory-v1/asset.manifest.json", "models/world/runtime/forest-understory-v1/asset.manifest.json") &&
                    stageAsset("models/world/runtime/forest-understory-v1/horde-fern-open-clump.glb", "models/world/runtime/forest-understory-v1/horde-fern-open-clump.glb") &&
                    stageAsset("models/world/runtime/forest-understory-v1/horde-fern-small-clump.glb", "models/world/runtime/forest-understory-v1/horde-fern-small-clump.glb");
            if (!chapterDressingStaged) throw new IllegalStateException("Required graveyard and woodland runtime assets could not be staged.");
            if (BuildConfig.VIEWMODEL_CANDIDATE && !stageAsset(
                    "models/player/viewmodel/runtime/candidate-receipt.json",
                    "models/player/viewmodel/runtime/candidate-receipt.json")) {
                throw new IllegalStateException("Opt-in viewmodel candidate receipt could not be staged.");
            }
        return new boolean[]{skeletonStaged, lichStaged, materialsStaged, heldItemsStaged};
    }

    static final class StartupDiagnostics {
        final boolean assetsPrepared;
        final String text;
        StartupDiagnostics(boolean assetsPrepared,String text) {this.assetsPrepared=assetsPrepared;this.text=text;}
    }

    private void collectInitialDiagnostics() {
        if(startupAssetsPending || campaignDestroyed || openingBenchmarkRecoveryLaunch)return;
        if(startupAssetsAttempt==Long.MAX_VALUE) {startupAssetsFailed=true;showStartupLoading();return;}
        final long attempt=++startupAssetsAttempt,epoch=campaignConfigurationEpoch;
        startupAssetsPending=true;startupAssetsPrepared=false;startupAssetsFailed=false;
        try {startupCompatibilityAttempt=ProbeBridge.beginCompatibilityStartupAttempt();}
        catch(RuntimeException | LinkageError unavailable) {startupCompatibilityAttempt=0;}
        try {StartupAssetWork.execute(() -> {
            // A queued obsolete Activity never starts a second writer. An already
            // running writer finishes before the single queue starts its successor.
            if(campaignDestroyed || campaignActivityEpochs.get()!=epoch)return;
            StartupDiagnostics prepared;
            try {prepared=prepareInitialDiagnostics();}
            catch(Throwable unavailable) {prepared=new StartupDiagnostics(false,"Startup preparation failed: "+unavailable.getMessage());}
            final StartupDiagnostics result=prepared;
            handler.post(() -> completeInitialDiagnostics(epoch,attempt,result));
        });}catch(RuntimeException unavailable) {
            completeInitialDiagnostics(epoch,attempt,new StartupDiagnostics(false,"Startup work could not be queued."));
        }
    }

    private void completeInitialDiagnostics(long epoch,long attempt,StartupDiagnostics result) {
        if(campaignDestroyed || isFinishing() || isDestroyed() || campaignActivityEpochs.get()!=epoch || epoch!=campaignConfigurationEpoch ||
           attempt!=startupAssetsAttempt)return;
        startupAssetsPending=false;startupAssetsPrepared=result.assetsPrepared;
        startupAssetsFailed=!result.assetsPrepared;reportText=result.text;
        if(!result.assetsPrepared && startupCompatibilityAttempt>0) {
            try {ProbeBridge.failCompatibilityAssetPreparation(startupCompatibilityAttempt);}
            catch(RuntimeException | LinkageError unavailable) { /* Optional diagnostics cannot block Close/Retry. */ }
        }
        if(reportTextView!=null)reportTextView.setText(reportText);
        if(!resumed)return; // Resume observes the retained result; never opens UI in background.
        if(startupAssetsPrepared)startSurfaceIfReady();
        if(startupUiVisible)showStartupLoading();
    }

    // Native probe/cache/report work only. No UI, surface/lifecycle calls or gameplay.
    StartupDiagnostics prepareInitialDiagnostics() {
        boolean assetsPrepared=false;
        String preparedText;
        try {
            final String textReport = ProbeBridge.getTextReport();
            final String jsonReport = ProbeBridge.getJsonReport();
            final String filesRoot = getFilesDir().getAbsolutePath();
            for (final String legacy : new String[]{"diff-array-512.rgba", "normal-array-512.rgba", "arm-array-512.rgba"}) {
                final File stale = new File(getFilesDir(), legacy);
                if (stale.exists()) stale.delete();
            }
            final boolean[] staged = stageRuntimeAssetCache();
            final boolean skeletonStaged = staged[0], lichStaged = staged[1];
            final boolean materialsStaged = staged[2], heldItemsStaged = staged[3];
            assetsPrepared=skeletonStaged && lichStaged && materialsStaged && heldItemsStaged;
            boolean written=false;
            try {written=ProbeBridge.writeReports(filesRoot);}
            catch(Throwable reportUnavailable) { /* Optional report IO cannot invalidate prepared runtime assets. */ }
            final StringBuilder output = new StringBuilder(textReport).append('\n');
            if (textReport.contains("RT mode: Unsupported")) output.append("Unsupported: fake RT fallback is disabled.\n\n");
            output.append("Reports written: ").append(written ? "yes" : "no").append('\n');
            output.append("Animated skeleton staged: ").append(skeletonStaged ? "yes" : "no").append('\n');
            output.append("Animated lich placeholder staged: ").append(lichStaged ? "yes" : "no").append('\n');
            output.append("ASTC PBR material arrays staged: ").append(materialsStaged ? "yes" : "no").append('\n');
            output.append("Production PBR held items/player staged: ").append(heldItemsStaged ? "yes" : "no").append('\n');
            output.append("Report directory: ").append(filesRoot).append('/').append(REPORT_DIRECTORY).append('\n');
            output.append("Report files: ").append(TEXT_REPORT_FILE).append(", ").append(JSON_REPORT_FILE).append('\n');
            output.append("JSON sample:\n").append(jsonReport);preparedText=output.toString();
        } catch(Throwable error) {preparedText="Unable to prepare the native Vulkan RT renderer.\n\n"+error.getMessage();}
        return new StartupDiagnostics(assetsPrepared,preparedText);
    }

    private boolean isMenuRuntimeReady() {
        if(!resumed || surfaceRequestGeneration<=0 || (!startupAssetsPrepared && !openingBenchmarkRecoveryLaunch))return false;
        try {
            if(ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration)!=1)return false;
            if(!entryMenuEnabled || entryMenuAdmittedGeneration==surfaceRequestGeneration)return true;
            EntryMenuState entry=EntryMenuState.decode(ProbeBridge.getEntryMenuState());
            if(entry!=null && entry.isEntryPresented(surfaceRequestGeneration) && entry.phase==EntryMenuState.PHASE_IDLE) {
                entryMenuAdmittedGeneration=surfaceRequestGeneration;return true;
            }
        } catch(RuntimeException | LinkageError unavailable) { /* No assumed readiness. */ }
        return false;
    }

    private void showStartupLoading() {
        startupUiVisible=true;menuVisible=true;interfaceVisible=false;diagnosticsVisible=false;
        setGameplayPaused(true);clearTouchState();
        entryPlayButton=entrySettingsButton=entryMoreButton=null;
        entryMenuPanel=null;entryMenuStatus=null;entryMenuProgress=null;
        menuScrim.setVisibility(View.VISIBLE);menuScrim.removeAllViews();
        menuScrim.setBackgroundColor(0xFF050403);
        diagnosticsPanel.setVisibility(View.GONE);
        for(View control:new View[]{menuButton,attackButton,parryButton,dodgeButton,runButton,crouchButton,
                interactButton,toggleHeldLightPoseButton,rtStatus,vitalityStatus,flaskPanel,developerOverlay})
            if(control!=null)control.setVisibility(View.GONE);
        int runtime=0;
        try {if(surfaceRequestGeneration>0)runtime=ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration);}
        catch(RuntimeException | LinkageError unavailable) {runtime=3;}
        startupShownRuntime=runtime;
        final boolean failed=startupAssetsFailed || startupEntryFailed || runtime==2 || runtime==3;
        LinearLayout panel=createPanel(getString(R.string.entry_menu_brand),failed?"COULD NOT LOAD":"LOADING");
        addBody(panel,runtime==2 ? "This device cannot run Horde’s required hardware ray tracing." :
                failed?"Horde could not finish loading. You can retry or leave.":"Loading…");
        if(!failed && !isReducedMotionEnabled()) {
            ProgressBar spinner=new ProgressBar(this,null,android.R.attr.progressBarStyleSmall);
            spinner.setIndeterminate(true);spinner.setContentDescription("Loading");
            LinearLayout.LayoutParams spin=new LinearLayout.LayoutParams(dp(32),dp(32));spin.gravity=Gravity.CENTER_HORIZONTAL;
            panel.addView(spinner,spin);
        }
        if(failed) {
            Button retry=addEntryMenuButton(panel,"Retry",this::retryStartupLoading,true);
            retry.setEnabled(!startupAssetsPending);
            addEntryMenuButton(panel,getString(R.string.compatibility_report),this::showCompatibilityReport,false);
        }
        addEntryMenuButton(panel,"Cancel",() -> {if(startupUiVisible)showBackExitConfirmation();},false);
        attachPanel(panel);
        menuScrim.setBackgroundColor(0xFF050403); // attachPanel normally selects a translucent menu.
    }

    private void retryStartupLoading() {
        if(!startupUiVisible || startupAssetsPending || campaignDestroyed || !resumed)return;
        int runtime=0;
        try {if(surfaceRequestGeneration>0)runtime=ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration);}
        catch(RuntimeException | LinkageError unavailable) {runtime=3;}
        if(!startupAssetsFailed && !startupEntryFailed && runtime!=2 && runtime!=3)return; // Detached old Retry cannot restart a healthy/pending owner.
        startupEntryFailed=false;
        if(!startupAssetsPrepared)collectInitialDiagnostics();
        else {stopSurface();entryMenuAdmittedGeneration=0;startSurfaceIfReady();}
        showStartupLoading();
    }

    private void showCompatibilityReport() {
        if(campaignDestroyed || isFinishing() || (!startupUiVisible && !diagnosticsVisible))return;
        if(compatibilityReportDialog!=null && compatibilityReportDialog.pickerOutstanding()) {
            Toast.makeText(this,"Finish the current file choice before opening another report.",Toast.LENGTH_LONG).show();return;
        }
        if(compatibilityReportDialog!=null)compatibilityReportDialog.close();
        compatibilityReportDialog=new CompatibilityReportDialog(this,reportExecutor,
            ProbeBridge::getCompatibilityReportRevision,
            (revision,id,utc,consent)->ProbeBridge.prepareCompatibilityReport(revision,id,utc,consent,
                Build.MODEL,"Android "+Build.VERSION.RELEASE+" (API "+Build.VERSION.SDK_INT+")"));
        compatibilityReportDialog.show();
    }

    private void configureSurface() {
        surfaceView.setClickable(true);
        surfaceView.addOnLayoutChangeListener((view,left,top,right,bottom,oldLeft,oldTop,oldRight,oldBottom) ->
            observeOpeningBenchmarkOutput(openingBenchmarkOutput==null?null:openingBenchmarkOutput.current(),true));
        surfaceView.getHolder().addCallback(new SurfaceHolder.Callback() {
            @Override
            public void surfaceCreated(final SurfaceHolder holder) {
                surfaceAvailable = true;
                currentSurface = holder.getSurface();
                startSurfaceIfReady();
            }

            @Override
            public void surfaceChanged(final SurfaceHolder holder, final int format, final int width, final int height) {
                currentSurface = holder.getSurface();
                observeOpeningBenchmarkOutput(openingBenchmarkOutput==null?null:openingBenchmarkOutput.current(),true);
            }

            @Override
            public void surfaceDestroyed(final SurfaceHolder holder) {
                cancelOpeningBenchmarkRequest();
                surfaceAvailable = false;
                currentSurface = null;
                logSurfaceLifecycle("surfaceDestroyed");
                stopSurface();
            }
        });
    }

    private void startSurfaceIfReady() {
        if (openingBenchmarkRecoveryRejected || !resumed || !surfaceAvailable || surfaceRequestGeneration != 0 || currentSurface == null) return;
        if(!startupAssetsPrepared && !openingBenchmarkRecoveryLaunch)return;
        try {
            if (entryMenuEnabled) {
                entryPlayRequested = false;
                ProbeBridge.setEntryMenu(true, entryMenuSidePage, isReducedMotionEnabled(), false, 0);
            }
            surfaceRequestGeneration = ProbeBridge.startDiagnosticSurface(currentSurface, getFilesDir().getAbsolutePath());
            surfaceStarted = false; // Accepted/pending is distinct from an RT-presented frame.
            if (surfaceRequestGeneration > 0) diagnosticNativeSessionStarted = true;
            setGameplayPaused(menuVisible || diagnosticsVisible || openingBenchmarkCancelRequested);
            if (entryMenuEnabled) publishEntryMenuState();
            if (surfaceRequestGeneration == 0) {
                if(startupUiVisible) {startupEntryFailed=true;showStartupLoading();}
                else {reportTextView.append("\n\nRenderer surface failed to start.");showDiagnostics(true);}
            }
        } catch (final Throwable error) {
            if(startupUiVisible) {startupEntryFailed=true;showStartupLoading();}
            else {reportTextView.append("\n\nRenderer surface failure: " + error.getMessage());showDiagnostics(true);}
        }
    }

    private void logSurfaceLifecycle(String reason) {
        if (!BuildConfig.DEBUG) return;
        Log.i("HordeSurfaceLifecycle", "reason=" + reason + " activity=" + System.identityHashCode(this) +
                " generation=" + surfaceRequestGeneration + " resumed=" + resumed +
                " available=" + surfaceAvailable + " started=" + surfaceStarted +
                " focus=" + hasWindowFocus() + " changingConfiguration=" + isChangingConfigurations() +
                " finishing=" + isFinishing() + " controllerMode=" + controllerMode);
    }

    private void stopSurface() {
        dismissCombatTeachingCard();
        respondedCombatTeachingCard = 0;
        stopPrivateLichRevivalAudio();
        cancelOpeningBenchmarkRequest();
        stopChapterAmbience();
        stopKitAnkleFoley();
        cancelCombatTeachingPromptPoll();
        clearCombatTeachingPrompt();
        stopMenuAmbience();
        setBenchmarkStatusExpanded(false);
        if (musicPlayback != null) musicPlayback.setSuspended(true);
        final long generation = surfaceRequestGeneration;
        final boolean terminal = shouldForceIdlePipelineTrim();
        if (generation > 0) {
            ProbeBridge.setIdlePipelineRetentionEligible(generation, !terminal && canRetainIdlePipelines());
        }
        surfaceRequestGeneration = 0;
        surfaceStarted = false;
        if (generation != 0) ProbeBridge.stopDiagnosticSurface(generation); // Cancels pending starts too; no join.
        if (terminal) signalTerminalIdlePipelineTrim();
    }

    private boolean canRetainIdlePipelines() {
        try {
            final ActivityManager manager = (ActivityManager)getSystemService(Context.ACTIVITY_SERVICE);
            if (manager == null || manager.isLowRamDevice()) return false;
            final ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
            manager.getMemoryInfo(memory);
            return !memory.lowMemory;
        } catch (RuntimeException unavailable) {
            return false;
        }
    }

    private boolean shouldForceIdlePipelineTrim() {
        return isFinishing() && !isChangingConfigurations();
    }

    private void signalTerminalIdlePipelineTrim() {
        if (terminalIdlePipelineTrimSignalled || !diagnosticNativeSessionStarted) return;
        terminalIdlePipelineTrimSignalled = true;
        ProbeBridge.trimIdlePipelineCache();
    }

    private void trimIdlePipelinesForMemoryPressure() {
        if (diagnosticNativeSessionStarted) ProbeBridge.trimIdlePipelineCache();
    }

    private void suspendSurfaceForLifecycle() {
        if (surfaceRequestGeneration == 0) return;
        try {
            if (ProbeBridge.setDiagnosticSurfaceSuspended(surfaceRequestGeneration, true)) return;
        } catch (RuntimeException | LinkageError ignored) { /* Fall back to full retirement. */ }
        stopSurface();
    }

    private void resumeSurfaceForLifecycle() {
        if (surfaceRequestGeneration == 0) return;
        try {
            if (ProbeBridge.setDiagnosticSurfaceSuspended(surfaceRequestGeneration, false)) return;
        } catch (RuntimeException | LinkageError ignored) { /* Stale/failed requests get a fresh surface. */ }
        stopSurface();
    }

    private void configureTouchControls() {
        surfaceView.setOnTouchListener((view, event) -> {
            if (menuVisible || diagnosticsVisible || deathOverlayVisible || benchmarkRunning || ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1) return true;
            final int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
                final int index = event.getActionIndex();
                final int pointerId = event.getPointerId(index);
                final float x = event.getX(index);
                if (x < view.getWidth() * 0.5f && activePointers[0] == -1) {
                    activePointers[0] = pointerId;
                    viewControls[5] = x;
                    viewControls[6] = event.getY(index);
                } else if (activePointers[1] == -1) {
                    activePointers[1] = pointerId;
                    viewControls[3] = x;
                    viewControls[4] = event.getY(index);
                }
                view.performClick();
                return true;
            }
            if (action == MotionEvent.ACTION_MOVE) {
                final float sensitivity = preferences.getInt("look_sensitivity", 100) / 100.0f;
                for (int i = 0; i < event.getPointerCount(); ++i) {
                    final int pointerId = event.getPointerId(i);
                    if (pointerId == activePointers[0]) {
                        final float dx = event.getX(i) - viewControls[5];
                        final float dy = event.getY(i) - viewControls[6];
                        viewControls[7] = clamp(dx / Math.max(view.getWidth() * 0.16f, 1.0f), -1.0f, 1.0f);
                        viewControls[8] = clamp(-dy / Math.max(view.getHeight() * 0.16f, 1.0f), -1.0f, 1.0f);
                    } else if (pointerId == activePointers[1]) {
                        final float dx = event.getX(i) - viewControls[3];
                        final float dy = event.getY(i) - viewControls[4];
                        viewControls[3] = event.getX(i);
                        viewControls[4] = event.getY(i);
                        viewControls[0] += dx * 0.0036f * sensitivity;
                        viewControls[1] = clamp(viewControls[1] - dy * 0.0028f * sensitivity, -0.32f, 0.28f);
                    }
                }
                pushViewControls();
                return true;
            }
            if (action == MotionEvent.ACTION_CANCEL) {
                clearRunIntent();
                clearCrouchIntent();
                if (swingTouch != null) swingTouch.cancel();
                if (dodgeTouch != null) dodgeTouch.cancel();
                TouchControlState.cancelGesture(activePointers, viewControls);
                parryTouchActive = false;
                parryTouchPointerId = -1;
                parryRequestedOnTouchDown = false;
                if (parryButton != null) parryButton.setPressed(false);
                pushViewControls();
                return true;
            }
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP) {
                final int pointerId = event.getPointerId(event.getActionIndex());
                TouchControlState.finishPointer(activePointers, viewControls, pointerId);
                pushViewControls();
                return true;
            }
            return true;
        });
    }

    private boolean shouldUseEntryMenu(final boolean firstLaunch) {
        return EntryMenuState.shouldShowAtLaunch(firstLaunch, debugAutomationAutostart,
                debugCaptureUiSuppressed, pendingDebugCheckpoint >= 0, pendingDebugCapture,
                pendingDebugReplay, benchmarkAutomationId != null, debugRtLabAccess);
    }

    private void showMainMenu(final boolean firstLaunch) {
        if(openingBenchmarkRecoveryRejected) { showOpeningBenchmarkRecoveryBlocked();return; }
        if(openingBenchmarkPending()) { showOpeningBenchmarkProgress(); return; }
        invalidateLookoutObjective();
        if(!isMenuRuntimeReady()) {showStartupLoading();return;}
        startupUiVisible=false;
        if (shouldUseEntryMenu(firstLaunch)) {
            entryMenuEnabled = true;
            entryMenuSidePage = false;
            entryPlayRequested = false;
            entryMenuFailed = false;
            showEntryMenu(false);
            return;
        }
        if (entryMenuEnabled) {
            showEntryMenu(false);
            return;
        }
        closeBenchmarkSummaryReview();
        interfaceVisible=false;
        setBenchmarkStatusExpanded(false);
        rtLabVisible = false;
        rtLabTelemetry = null;
        handler.removeCallbacks(refreshRtLabTelemetry);
        benchmarkReportVisible = false;
        diagnosticsVisible = false;
        diagnosticsPanel.setVisibility(View.GONE);
        menuVisible = true;
        setGameplayPaused(true);
        clearTouchState();
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();

        final LinearLayout panel = createPanel("HORDE LANTERN RT", getString(R.string.alpha_version));
        addBody(panel, getString(R.string.hardware_requirement));
        addMenuButton(panel, firstLaunch || firstMenu ? getString(R.string.start_demo) : getString(R.string.resume_demo), () -> {
            playSound("ui_select", 0.18f);
            firstMenu = false;
            hideMenu();
        });
        addMenuButtonRow(panel, "Save checkpoint", () -> showCampaignMenu(CampaignMenuState.SAVE_MANUAL),
                "Load checkpoint", () -> showCampaignMenu(CampaignMenuState.LOAD));
        final LookoutObjectiveState lookout=readLookoutObjective();
        if(lookout!=null && lookout.available) {
            final long menuEpoch=lookoutObjectiveEpoch;
            addMenuButton(panel,lookout.isLookout()?"Lookout objective":"Bellwether directions",() -> {
                if(menuEpoch==lookoutObjectiveEpoch)showLookoutObjective(lookout);
            });
        }
        final Runnable restartAction = () -> {
            playSound("ui_select", 0.18f);
            resetRoute();
            firstMenu = false;
            hideMenu();
        };
        addMenuButtonRow(panel,
                getString(R.string.restart_route), restartAction,
                getString(R.string.controls), this::showControls);
        addMenuButtonRow(panel,
                getString(R.string.settings), this::showSettings,
                getString(R.string.technical_info), () -> showDiagnostics(false));
        if (rtLabUnlocked || debugRtLabAccess) {
            addMenuButton(panel, getString(R.string.rt_lab), () -> openRtLab(false));
        }
        addMenuButton(panel, getString(R.string.playtest_report), this::showPlaytestReport);
        addMenuButtonRow(panel,
                getString(R.string.more_by_samfa12), this::openSamfa12Website,
                getString(R.string.check_for_updates), () -> checkForUpdates(true));
        addMenuButtonRow(panel,
                getString(R.string.credits), this::showCredits,
                getString(R.string.quit_to_main_menu), this::returnGameplayToMainMenu);
        attachPanel(panel);
    }

    private LookoutObjectiveState readLookoutObjective() {
        if(!resumed || entryMenuEnabled || deathOverlayVisible || endingOverlayVisible ||
                graphicsVisible || graphicsSceneRestoring || campaignMenuVisible ||
                (campaignState!=null && campaignState.loadBarrier()) ||
                ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration)!=1)return null;
        try {
            return LookoutObjectiveState.decode(ProbeBridge.getLookoutObjectiveState(surfaceRequestGeneration),
                    surfaceRequestGeneration);
        } catch(RuntimeException | LinkageError unavailable) {return null;}
    }

    private void invalidateLookoutObjective() {
        lookoutObjectiveVisible=false;lookoutObjectiveState=null;lookoutObjectivePanel=null;++lookoutObjectiveEpoch;
    }

    private void showLookoutObjective(LookoutObjectiveState expected) {
        if(!menuVisible || !controllerWindowFocused || expected==null || !expected.matches(readLookoutObjective()))return;
        final String text;
        try {
            text = ProbeBridge.getLookoutObjectiveText(expected.surfaceGeneration, expected.worldGeneration, expected.objective);
        } catch (RuntimeException | LinkageError unavailable) {return;}
        if (text==null || text.isEmpty())return;
        // Opening is an explicit pause-menu action. No arrival poll invokes this page.
        clearTouchState();setGameplayPaused(true);
        invalidateLookoutObjective();lookoutObjectiveVisible=true;lookoutObjectiveState=expected;
        final long epoch=lookoutObjectiveEpoch;
        menuScrim.removeAllViews();
        final boolean lookout = expected.isLookout();
        final MenuReadingHeading reading = lookout ? null : new MenuReadingHeading(this);
        final LinearLayout panel=lookout ? createPanel("The road ahead","FOREST LOOKOUT") :
                createPanel("Directions","BELLWETHER",reading);
        lookoutObjectivePanel=panel;
        addBody(panel,text);
        final Button exploring=createMenuButton("Continue exploring",() -> finishLookoutObjective(epoch,expected,this::hideMenu));
        panel.addView(exploring,menuButtonLayoutParams());
        if (lookout)
            addMenuButton(panel,"Return to menu",() -> finishLookoutObjective(epoch,expected,this::returnGameplayToMainMenu));
        else
            addMenuButton(panel,"Back to pause menu",() -> finishLookoutObjective(epoch,expected,() -> showMainMenu(false)));
        attachPanel(panel);
        if (reading != null) reading.requestFocus();
        else if(controllerMode)ControllerNavigation.ensureFocus(menuScrim);
        else exploring.requestFocus();
    }

    private void cancelLookoutObjective() {
        final LookoutObjectiveState shown = lookoutObjectiveState;
        if(shown!=null)
            finishLookoutObjective(lookoutObjectiveEpoch,shown,shown.isLookout()?this::hideMenu:() -> showMainMenu(false));
    }

    private void finishLookoutObjective(long epoch,LookoutObjectiveState expected,Runnable action) {
        if(!lookoutObjectiveVisible || epoch!=lookoutObjectiveEpoch || !resumed || !controllerWindowFocused)return;
        ViewParent owner=lookoutObjectivePanel==null?null:lookoutObjectivePanel.getParent();
        while(owner instanceof View && owner!=menuScrim)owner=owner.getParent();
        if(owner!=menuScrim)return;
        if(!expected.matches(readLookoutObjective())) {
            showMainMenu(false);return; // A replaced world remains paused; old UI cannot resume it.
        }
        invalidateLookoutObjective();clearTouchState();
        action.run();
    }

    private void returnGameplayToMainMenu() {
        // Complete storage transactions before changing scene ownership. This
        // navigation neither resets the route nor creates/overwrites a save.
        if(openingBenchmarkPending() || openingBenchmarkRecoveryRejected || campaignBusy()) return;
        if(!requestCampaignEnd(false)) return;
        campaignEndFromDeath=deathOverlayVisible;campaignEndFromEnding=endingOverlayVisible;
        setGameplayPaused(true);
        clearTouchState();pauseChapterVoice(true);
        ++delayedGameplayFeedbackGeneration;
        cancelCombatTeachingPromptPoll();clearCombatTeachingPrompt();
        invalidateLookoutObjective();closeBenchmarkSummaryReview();
        deathOverlayVisible=false;endingOverlayVisible=false;
        retryPending=false;confirmedRetryPending=false;
        campaignMenuVisible=false;campaignRequest=0;campaignLoadedReady=false;
        campaignFromDeath=false;campaignDeathLoadCommitted=false;campaignDeathMessage=null;
        handler.removeCallbacks(refreshCampaignMenu);
        rtLabVisible=false;rtLabTelemetry=null;handler.removeCallbacks(refreshRtLabTelemetry);
        graphicsVisible=false;diagnosticsVisible=false;benchmarkReportVisible=false;
        setBenchmarkStatusExpanded(false);
        entryMenuAdmittedGeneration=0; // Showcase cannot certify the new Entry scene.
        entryMenuEnabled=true;entryMenuSidePage=false;entryPlayRequested=false;entryMenuFailed=false;
        publishEntryMenuState(); // Existing native retirement and fresh-presentation gate.
        showEntryMenu(false);
    }

    private boolean requestCampaignEnd(boolean acknowledgeFailure) {
        return requestCampaignEnd(acknowledgeFailure,false);
    }

    private boolean requestCampaignEnd(boolean acknowledgeFailure,boolean quiet) {
        if(!resumed || surfaceRequestGeneration<=0)return false;
        long request=0;
        try { request=ProbeBridge.requestCampaign(CampaignMenuState.END_GAME,0,
                acknowledgeFailure?1:0,surfaceRequestGeneration); }
        catch(RuntimeException | LinkageError unavailable) { request=0; }
        if(request<=0) {
            if(!quiet)android.widget.Toast.makeText(this,"Please wait for the current operation to finish, then try again.",android.widget.Toast.LENGTH_SHORT).show();
            return false;
        }
        campaignEndRequest=request;campaignEndRequestGeneration=surfaceRequestGeneration;
        campaignEndPending=true;
        return true;
    }

    private boolean pollCampaignEndForEntry() {
        final CampaignMenuState end;
        try { end=CampaignMenuState.decode(ProbeBridge.getCampaignState()); }
        catch(RuntimeException | LinkageError unavailable) { return campaignEndPending; }
        if(end==null || !end.current(surfaceRequestGeneration))return campaignEndPending;
        if(!campaignEndPending) {
            // Activity recreation can discard Java fields while the native
            // owner is still finishing the user's explicit return request.
            if(end.lastOperation!=CampaignMenuState.END_GAME || end.activeSlot<0 ||
               (end.phase!=CampaignMenuState.SAVING && end.phase!=CampaignMenuState.FAILED))return false;
            campaignEndPending=true;campaignEndRequest=end.ackRequest;
            campaignEndRequestGeneration=surfaceRequestGeneration;
        }
        if(end.ackRequest>=campaignEndRequest && end.lastOperation==CampaignMenuState.END_GAME) {
            if(end.phase==CampaignMenuState.FAILED) {
                showCampaignEndFailure();return true;
            }
            if(end.phase==CampaignMenuState.READY && end.activeSlot<0 && end.error==0) {
                if(campaignState!=null && campaignState.surfaceGeneration==end.surfaceGeneration &&
                        end.revision<campaignState.revision)return true;
                // Benchmark admission reads this cache after the normal save-menu
                // poll has stopped. Publish the acknowledged closed state first.
                campaignState=end;campaignPublicationValid=true;
                campaignEndPending=false;campaignEndRequest=0;return false;
            }
        }
        // A lifecycle replacement requires current generation admission. The
        // native logical intent persists; do not automatically acknowledge a failure.
        if(campaignEndRequestGeneration!=surfaceRequestGeneration && !end.loadBarrier())
            requestCampaignEnd(false,true);
        return true;
    }

    private void showCampaignEndFailure() {
        if(!resumed || isFinishing() || (campaignEndFailureDialog!=null && campaignEndFailureDialog.isShowing()))return;
        final AlertDialog dialog=new AlertDialog.Builder(this)
                .setTitle("Latest save not confirmed")
                .setMessage("Your existing save files have not been cleared. The latest save could not be confirmed. Stay in the paused game to review your saves, or explicitly return without relying on this new save.")
                .setPositiveButton("Return without new save",null)
                .setNegativeButton("Stay in paused game",null)
                .setCancelable(false).create();
        campaignEndFailureDialog=dialog;
        dialog.setOnDismissListener(ignored -> {if(campaignEndFailureDialog==dialog)campaignEndFailureDialog=null;});
        dialog.setOnShowListener(ignored -> {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(view -> {
                // This is the only path that acknowledges the native save failure.
                if(requestCampaignEnd(true))dialog.dismiss();
            });
            dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(view -> {
                if(cancelCampaignEndToPausedGame())dialog.dismiss();
            });
        });
        dialog.show();
    }

    private boolean cancelCampaignEndToPausedGame() {
        if(!resumed || surfaceRequestGeneration<=0)return false;
        final long cancelled;
        try { cancelled=ProbeBridge.requestCampaign(CampaignMenuState.CANCEL,0,0,surfaceRequestGeneration); }
        catch(RuntimeException | LinkageError unavailable) { return false; }
        if(cancelled<=0)return false;
        campaignEndPending=false;campaignEndRequest=0;
        handler.removeCallbacks(refreshEntryMenu);
        entryMenuEnabled=false;entryMenuSidePage=false;entryPlayRequested=false;
        try { ProbeBridge.setEntryMenu(false,false,isReducedMotionEnabled(),false,surfaceRequestGeneration); }
        catch(RuntimeException | LinkageError unavailable) { /* Retain the paused game and its saves. */ }
        setGameplayPaused(true);clearTouchState();firstMenu=false;
        if(campaignEndFromDeath)renderDeathOverlay();
        else if(campaignEndFromEnding) {menuVisible=false;showEndingOverlay();}
        else showMainMenu(false);
        return true;
    }

    private boolean isReducedMotionEnabled() {
        return InterfacePreferences.reducedMotionEnabled(InterfacePreferences.read(preferences),
                isSystemReducedMotionEnabled());
    }

    private boolean isSystemReducedMotionEnabled() {
        try {
            if (Build.VERSION.SDK_INT >= 26) return !ValueAnimator.areAnimatorsEnabled();
            return Settings.Global.getFloat(getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1.0f) == 0.0f;
        } catch (RuntimeException unavailable) {
            return false;
        }
    }

    private void publishEntryMenuState() {
        if (openingBenchmarkRecoveryRejected || !entryMenuEnabled || surfaceRequestGeneration <= 0) return;
        try {
            ProbeBridge.setEntryMenu(true, entryMenuSidePage, isReducedMotionEnabled(),
                    entryPlayRequested, surfaceRequestGeneration);
            handler.removeCallbacks(refreshEntryMenu);
            handler.post(refreshEntryMenu);
        } catch (RuntimeException | LinkageError unavailable) {
            showEntryMenuFailure("The native entry scene is unavailable.");
        }
    }

    private void showEntryMenu(final boolean sidePage) {
        if(!isMenuRuntimeReady()) {
            showStartupLoading();
            publishEntryMenuState(); // Request the profile before waiting for its owning presentation.
            return;
        }
        startupUiVisible=false;
        invalidateLookoutObjective();
        closeBenchmarkSummaryReview();
        benchmarkReportVisible = false;
        interfaceVisible = false;
        menuVisible = true;
        entryMenuSidePage = sidePage;
        entryPlayButton = null;
        entrySettingsButton = null;
        entryMoreButton = null;
        entryMenuStatus = null;
        entryMenuProgress = null;
        setGameplayPaused(true);
        clearTouchState();
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        diagnosticsPanel.setVisibility(View.GONE);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();
        if (!sidePage) {
            showEntryComposition();
            applyEntryMenuAvailability(null);
            publishEntryMenuState();
            return;
        }
        entryMenuPanel = createPanel("HORDE LANTERN", sidePage ?
                (entryMenuSidePage ? getString(R.string.entry_more_eyebrow) : getString(R.string.entry_settings_eyebrow)) :
                getString(R.string.entry_menu_eyebrow));
        entryMenuPanel.setPadding(dp(16), dp(16), dp(16), dp(18));
        final String heading = sidePage ? getString(entryMenuSidePage ? R.string.entry_more : R.string.settings) :
                getString(R.string.entry_menu_title);
        final TextView headingView = new TextView(this);
        headingView.setText(heading);
        headingView.setTextColor(HordeUiTokens.PARCHMENT);
        headingView.setTextSize(22);
        headingView.setTypeface(Typeface.create(Typeface.SERIF, Typeface.BOLD));
        headingView.setPadding(0, dp(5), 0, dp(12));
        entryMenuPanel.addView(headingView, matchWrap());
        entryMenuStatus = new TextView(this);
        entryMenuStatus.setTextColor(HordeUiTokens.MUTED);
        entryMenuStatus.setTextSize(12);
        entryMenuStatus.setVisibility(View.GONE);
        entryMenuStatus.setPadding(0, dp(6), 0, dp(6));
        entryMenuPanel.addView(entryMenuStatus, matchWrap());
        entryMenuProgress = new ProgressBar(this, null, android.R.attr.progressBarStyleSmall);
        entryMenuProgress.setIndeterminate(true);
        entryMenuProgress.setContentDescription(getString(R.string.entry_menu_loading));
        entryMenuProgress.setVisibility(View.GONE);
        final LinearLayout.LayoutParams progressLayout = new LinearLayout.LayoutParams(dp(32), dp(32));
        progressLayout.topMargin = dp(4);
        entryMenuPanel.addView(entryMenuProgress, progressLayout);
        if (!sidePage) {
            entryPlayButton = addEntryMenuButton(entryMenuPanel, getString(R.string.entry_play), this::requestEntryPlay, true);
            entrySettingsButton = addEntryMenuButton(entryMenuPanel, getString(R.string.settings), () -> {
                entryMenuSidePage = true;
                publishEntryMenuState();
                showSettings();
            }, false);
            entryMoreButton = addEntryMenuButton(entryMenuPanel, getString(R.string.entry_more), () -> {
                entryMenuSidePage = true;
                publishEntryMenuState();
                showEntryMorePage();
            }, false);
        } else {
            addEntryMenuButton(entryMenuPanel, getString(R.string.back), () -> showMainMenu(false), false);
        }
        attachEntryMenuPanel(entryMenuPanel);
        applyEntryMenuAvailability(null);
        publishEntryMenuState();
    }

    private void showEntryComposition() {
        // Independent native plaques leave the hanging RT lantern unobscured.
        // Intrinsic text widths include the owner's system font scale.
        menuScrim.setBackgroundColor(Color.TRANSPARENT);
        final LinearLayout host = new LinearLayout(this);
        host.setOrientation(LinearLayout.VERTICAL);
        final FrameLayout composition = new FrameLayout(this);
        host.addView(composition, new LinearLayout.LayoutParams(-1, -1));
        menuScrim.addView(host, new FrameLayout.LayoutParams(-1, -1));
        entryMenuPanel = host;

        int left = dp(16), right = dp(16), top = dp(16), bottom = dp(20);
        final WindowInsets insets = menuScrim.getRootWindowInsets();
        if (insets != null) {
            left = Math.max(left, insets.getStableInsetLeft() + dp(8));
            right = Math.max(right, insets.getStableInsetRight() + dp(8));
            top = Math.max(top, insets.getStableInsetTop() + dp(8));
            bottom = Math.max(bottom, insets.getStableInsetBottom() + dp(12));
        }
        final int width = getResources().getDisplayMetrics().widthPixels;
        final int height = getResources().getDisplayMetrics().heightPixels;
        final boolean portrait = height >= width;
        final int availableWidth = Math.max(dp(120), width - left - right);

        final TextView title = new TextView(this);
        title.setText(R.string.entry_menu_brand);
        title.setTextColor(HordeUiTokens.BRASS);
        title.setTextSize(portrait ? 34 : 28);
        title.setTypeface(Typeface.create(Typeface.SERIF, Typeface.BOLD));
        title.setShadowLayer(dp(3), 0, dp(2), Color.BLACK);
        final FrameLayout.LayoutParams titleLayout = new FrameLayout.LayoutParams(availableWidth, -2);
        titleLayout.gravity = Gravity.TOP | Gravity.START;
        titleLayout.setMargins(left, top, right, 0);
        composition.addView(title, titleLayout);

        entryPlayButton = createEntryPlaque(getString(R.string.entry_play), this::requestEntryPlay, true);
        entrySettingsButton = createEntryPlaque(getString(R.string.settings), () -> {
            if(!isMenuRuntimeReady())return;
            entryMenuSidePage = true; publishEntryMenuState(); showSettings();
        }, false);
        entryMoreButton = createEntryPlaque(getString(R.string.entry_more), () -> {
            if(!isMenuRuntimeReady())return;
            entryMenuSidePage = true; publishEntryMenuState(); showEntryMorePage();
        }, false);

        final int bottomPlaqueLimit = Math.max(dp(48), (availableWidth - dp(20)) / 2);
        final int secondaryPlaqueWidth = Math.max(
                entryPlaqueWidth(entryMoreButton, bottomPlaqueLimit),
                entryPlaqueWidth(entrySettingsButton, bottomPlaqueLimit));
        final int bottomPlaqueMargin = bottom + (portrait ? dp(72) : dp(12));
        final FrameLayout.LayoutParams moreLayout = new FrameLayout.LayoutParams(
                secondaryPlaqueWidth, -2);
        moreLayout.gravity = Gravity.BOTTOM | Gravity.START;
        moreLayout.setMargins(left, 0, right, bottomPlaqueMargin);
        composition.addView(entryMoreButton, moreLayout);
        final FrameLayout.LayoutParams settingsLayout = new FrameLayout.LayoutParams(
                secondaryPlaqueWidth, -2);
        settingsLayout.gravity = Gravity.BOTTOM | Gravity.END;
        settingsLayout.setMargins(left, 0, right, bottomPlaqueMargin);
        composition.addView(entrySettingsButton, settingsLayout);
        entryMoreButton.measure(View.MeasureSpec.makeMeasureSpec(moreLayout.width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.UNSPECIFIED));
        entrySettingsButton.measure(View.MeasureSpec.makeMeasureSpec(settingsLayout.width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.UNSPECIFIED));
        final int bottomPlaqueHeight = Math.max(entryMoreButton.getMeasuredHeight(), entrySettingsButton.getMeasuredHeight());
        final FrameLayout.LayoutParams playLayout = new FrameLayout.LayoutParams(
                entryPlaqueWidth(entryPlayButton, availableWidth), -2);
        // FrameLayout CENTER_HORIZONTAL applies the full left-right margin
        // difference. Centre in the physical safe span instead, including RTL.
        playLayout.gravity = Gravity.BOTTOM | Gravity.START;
        final int playSideSpace = (availableWidth - playLayout.width) / 2;
        playLayout.setMargins(left + playSideSpace, 0, right + playSideSpace,
                bottomPlaqueMargin + bottomPlaqueHeight + dp(16));
        // First controller/keyboard selection is Play; geometry still owns arrows.
        composition.addView(entryPlayButton, 1, playLayout);

        final LinearLayout loading = new LinearLayout(this);
        loading.setOrientation(LinearLayout.VERTICAL);
        loading.setGravity(Gravity.CENTER);
        entryMenuStatus = new TextView(this);
        entryMenuStatus.setTextColor(HordeUiTokens.PARCHMENT);
        entryMenuStatus.setTextSize(13);
        entryMenuStatus.setGravity(Gravity.CENTER);
        entryMenuStatus.setVisibility(View.GONE);
        loading.addView(entryMenuStatus, new LinearLayout.LayoutParams(-1, -2));
        entryMenuProgress = new ProgressBar(this, null, android.R.attr.progressBarStyleSmall);
        entryMenuProgress.setIndeterminate(true);
        entryMenuProgress.setContentDescription(getString(R.string.entry_menu_loading));
        entryMenuProgress.setVisibility(View.GONE);
        loading.addView(entryMenuProgress, new LinearLayout.LayoutParams(dp(32), dp(32)));
        final FrameLayout.LayoutParams loadingLayout = new FrameLayout.LayoutParams(availableWidth, -2);
        loadingLayout.gravity = Gravity.CENTER;
        loadingLayout.setMargins(left, 0, right, 0);
        composition.addView(loading, loadingLayout);
    }

    private Button createEntryPlaque(String label, Runnable action, boolean primary) {
        final Button button = createMenuButton(label, action);
        button.setTypeface(Typeface.create(Typeface.SERIF, Typeface.BOLD));
        button.setTextSize(primary ? 22 : 16);
        button.setGravity(Gravity.CENTER);
        button.setSingleLine(true);
        button.setMinimumHeight(dp(primary ? 64 : 52));
        button.setFocusable(true);
        button.setFocusableInTouchMode(false);
        styleActionButton(button, primary ? 0xFF513A20 : 0xFF33291F, HordeUiTokens.PARCHMENT);
        return button;
    }

    private int entryPlaqueWidth(Button button, int maximumWidth) {
        final int intrinsic = (int)Math.ceil(button.getPaint().measureText(button.getText().toString())) +
                button.getPaddingLeft() + button.getPaddingRight() + dp(12);
        return Math.min(maximumWidth, Math.max(dp(112), intrinsic));
    }

    private Button addEntryMenuButton(LinearLayout panel, String label, Runnable action, boolean primary) {
        final Button button = createMenuButton(label, action);
        // Keep D-pad/keyboard focusable without requesting touch-mode focus.
        // HordeUiTokens.button supplies a high-contrast focused border.
        button.setFocusable(true);
        button.setFocusableInTouchMode(false);
        button.setMinimumHeight(dp(primary ? 56 : 48));
        if (primary) styleActionButton(button, 0xFF513A20, HordeUiTokens.PARCHMENT);
        panel.addView(button, menuButtonLayoutParams());
        return button;
    }

    private void attachEntryMenuPanel(LinearLayout panel) {
        // The RT lantern remains visible through the transparent host; the
        // iron/brass plaque occupies only the left side of the composition.
        ensureEntryMenuTargets(panel);
        menuScrim.setBackgroundColor(0x26070605);
        final ScrollView scroller = new ScrollView(this);
        scroller.setFillViewport(false);
        scroller.addView(panel, new ScrollView.LayoutParams(-1, -2));
        final int width = getResources().getDisplayMetrics().widthPixels;
        final int height = getResources().getDisplayMetrics().heightPixels;
        final boolean portrait = height >= width;
        int start = dp(8), top = dp(16), bottom = dp(16);
        final WindowInsets insets = menuScrim.getRootWindowInsets();
        if (insets != null) {
            start = Math.max(start, insets.getStableInsetLeft() + dp(4));
            top = Math.max(top, insets.getStableInsetTop() + dp(8));
            bottom = Math.max(bottom, insets.getStableInsetBottom() + dp(8));
        }
        final int maxAvailable = Math.max(dp(144), width - start - dp(24));
        final int desiredWidth = (int)(width * (portrait ? 0.90f : 0.42f));
        final int panelWidth = Math.min(dp(400), Math.min(maxAvailable, Math.max(dp(144), desiredWidth)));
        final FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(panelWidth,
                FrameLayout.LayoutParams.WRAP_CONTENT);
        params.gravity = portrait ? Gravity.BOTTOM | Gravity.START : Gravity.CENTER_VERTICAL | Gravity.START;
        params.setMargins(start, top, dp(12), bottom);
        menuScrim.addView(scroller, params);
        entryMenuPanel = panel;
    }

    private void ensureEntryMenuTargets(ViewGroup parent) {
        for (int index = 0; index < parent.getChildCount(); ++index) {
            final View child = parent.getChildAt(index);
            if (child instanceof Button || child instanceof CheckBox || child instanceof SeekBar)
                child.setMinimumHeight(dp(48));
            if (child instanceof ViewGroup) ensureEntryMenuTargets((ViewGroup)child);
        }
    }

    private void showEntryMorePage() {
        if(openingBenchmarkPending()) { showOpeningBenchmarkProgress(); return; }
        entryPlayButton = null;
        entrySettingsButton = null;
        entryMoreButton = null;
        entryMenuStatus = null;
        entryMenuProgress = null;
        menuVisible = true;
        setGameplayPaused(true);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel("HORDE LANTERN", getString(R.string.entry_more_eyebrow));
        addBody(panel, getString(R.string.entry_more_description));
        addBody(panel,"The benchmark course speeds up or slows down with rendering speed. Normal gameplay does not.");
        addBody(panel,getString(R.string.benchmark_standard_scope));
        openingBenchmarkButton=addEntryMenuButton(panel,"Custom benchmark (unranked)",this::requestOpeningCustomBenchmark,false);
        openingBenchmarkButton.setEnabled(canRequestOpeningBenchmark());
        openingBenchmarkProvisionalButton=addEntryMenuButton(panel,getString(R.string.benchmark_standard),this::requestOpeningProvisionalBenchmark,false);
        openingBenchmarkProvisionalButton.setEnabled(canRequestOpeningBenchmark());
        addEntryMenuButton(panel, "Load checkpoint", () -> showCampaignMenu(CampaignMenuState.LOAD), false);
        addEntryMenuButton(panel, getString(R.string.controls), this::showControls, false);
        addEntryMenuButton(panel, getString(R.string.credits), this::showCredits, false);
        addEntryMenuButton(panel, getString(R.string.playtest_report), this::showPlaytestReport, false);
        addEntryMenuButton(panel, getString(R.string.technical_info), () -> showDiagnostics(false), false);
        if (rtLabUnlocked || debugRtLabAccess || ProbeBridge.isRtLabUnlockEligible())
            addEntryMenuButton(panel, getString(R.string.rt_lab), () -> openRtLab(false), false);
        addEntryMenuButton(panel, getString(R.string.check_for_updates), () -> checkForUpdates(true), false);
        addEntryMenuButton(panel, getString(R.string.more_by_samfa12), this::openSamfa12Website, false);
        addEntryMenuButton(panel, getString(R.string.quit), this::finishAndRemoveTask, false);
        addEntryMenuButton(panel, getString(R.string.back), () -> showMainMenu(false), false);
        attachEntryMenuPanel(panel);
    }

    private void showCampaignMenu(int action) {
        if(openingBenchmarkPending() || !isMenuRuntimeReady()) return;
        if(campaignState!=null && campaignState.pending()) return;
        if(deathOverlayVisible && (action!=CampaignMenuState.LOAD || retryPending)) return;
        campaignFromDeath=deathOverlayVisible;
        campaignDeathLoadCommitted=false;
        campaignReturnToDeathWhenSettled=false;
        campaignDeathLoadRequest=0;
        campaignDeathMessage=null;
        cancelPendingEntryPlay();
        if(!campaignFromDeath) showMainMenu(false);
        campaignMenuAction=action;
        campaignMenuVisible=true;
        campaignLoadedReady=false;
        if(campaignConfigured) campaignLocalMessage=null;
        else if(campaignLocalMessage==null) campaignLocalMessage="Preparing your saves…";
        entryMenuSidePage=entryMenuEnabled;
        publishEntryMenuState();
        setGameplayPaused(true);
        clearTouchState();
        renderCampaignMenu();
        if(campaignConfigured) sendCampaignRequest(CampaignMenuState.REFRESH,0,0);
        handler.removeCallbacks(refreshCampaignMenu);
        handler.post(refreshCampaignMenu);
    }

    private boolean campaignBusy() {
        return campaignRequest!=0 && (campaignState==null ||
                campaignState.ackRequest!=campaignRequest || campaignState.pending());
    }

    private void renderCampaignMenu() {
        if(!campaignMenuVisible || campaignDestroyed) return;
        menuVisible=true;
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();
        String title=campaignMenuAction==CampaignMenuState.NEW_GAME ? "New game" :
                campaignMenuAction==CampaignMenuState.SAVE_MANUAL ? "Save game" : "Load game";
        final LinearLayout panel=createPanel(title,campaignMenuAction==CampaignMenuState.LOAD ?
                "CHOOSE A SAVED GAME" : "CHOOSE A SLOT");
        if(campaignTestNamespace!=null) addBody(panel,"Test saves only");
        final CampaignMenuState shown=campaignState;
        if(campaignLocalMessage!=null) addBody(panel,campaignLocalMessage);
        else if(shown==null) addBody(panel,"Checking your saves…");
        else if(shown.error!=0 || shown.phase!=CampaignMenuState.READY) addBody(panel,shown.message());
        final boolean ready=campaignConfigured && campaignPublicationValid && shown!=null && shown.current(surfaceRequestGeneration) &&
                shown.phase!=CampaignMenuState.UNAVAILABLE && shown.error==0 && !campaignBusy() && !shown.pending() &&
                !campaignLoadedReady && !(shown.phase==CampaignMenuState.SUCCESS && shown.lastOperation==CampaignMenuState.LOAD);
        if(campaignMenuAction==CampaignMenuState.NEW_GAME && shown!=null) {
            boolean savedGame=false;
            for(int slot=0;slot<3;++slot)for(int kind=0;kind<2;++kind)
                savedGame|=shown.status(slot,kind)==CampaignMenuState.VALID;
            if(savedGame) {
                Button continueGame=addEntryMenuButton(panel,"Continue",() -> {
                    // Navigation only. Each slot selects its latest valid record.
                    if(campaignMenuVisible && campaignMenuAction==CampaignMenuState.NEW_GAME &&
                       campaignPublicationValid && campaignState==shown && shown.current(surfaceRequestGeneration) &&
                       shown.error==0 && !campaignBusy() && !shown.pending())showCampaignMenu(CampaignMenuState.LOAD);
                },true);
                continueGame.setEnabled(ready);
            }
        }
        if(campaignLoadedReady) addEntryMenuButton(panel,"Continue",this::resumeLoadedCampaign,true);
        if(campaignMenuAction==CampaignMenuState.SAVE_MANUAL) {
            addBody(panel,"Save at your latest checkpoint.");
            if(shown!=null && !shown.canSaveLatest) addBody(panel,"Reach a safe checkpoint before saving.");
        }
        final android.util.DisplayMetrics display=getResources().getDisplayMetrics();
        final boolean wideSlots=display.widthPixels>display.heightPixels && display.widthPixels/display.density>=680 &&
                getResources().getConfiguration().fontScale<=1.3f;
        LinearLayout slotRow=null;
        if(wideSlots) {
            panel.setPadding(dp(20),dp(12),dp(20),dp(12));
            slotRow=new LinearLayout(this);slotRow.setOrientation(LinearLayout.HORIZONTAL);
            panel.addView(slotRow,matchWrap());
        }
        for(int i=0;i<3;i++) {
            final int slot=i;
            final LinearLayout slotPanel;
            if(wideSlots) {
                slotPanel=new LinearLayout(this);slotPanel.setOrientation(LinearLayout.VERTICAL);
                slotPanel.setPadding(dp(8),0,dp(8),dp(8));
                final GradientDrawable surface=new GradientDrawable();surface.setColor(0xFF202427);
                surface.setCornerRadius(dp(4));surface.setStroke(dp(1),0xFF484335);slotPanel.setBackground(surface);
                LinearLayout.LayoutParams card=new LinearLayout.LayoutParams(0,LinearLayout.LayoutParams.WRAP_CONTENT,1);
                card.setMargins(dp(4),0,dp(4),0);slotRow.addView(slotPanel,card);
            } else slotPanel=panel;
            TextView slotTitle=new TextView(this);
            slotTitle.setText(getString(shown!=null && shown.activeSlot==slot ?
                    R.string.campaign_slot_current_title : R.string.campaign_slot_title,slot+1));
            slotTitle.setTextSize(17);slotTitle.setTypeface(Typeface.SANS_SERIF,Typeface.BOLD);
            slotTitle.setTextColor(HordeUiTokens.PARCHMENT);slotTitle.setPadding(0,dp(14),0,dp(4));
            slotPanel.addView(slotTitle,matchWrap());
            addBody(slotPanel,shown==null ? "Checking saves..." : shown.slotDescription(slot));
            if(wideSlots)slotPanel.getChildAt(slotPanel.getChildCount()-1).setMinimumHeight(dp(64));
            if(campaignMenuAction==CampaignMenuState.NEW_GAME && shown!=null && shown.hasUnreadable() && !shown.canStartNewGame(slot))
                addBody(slotPanel,"This slot cannot store new progress. Your files have been kept; choose another slot.");
            final int selectedKind=shown==null ? -1 : shown.selectedKind(slot);
            final int chosenAction=campaignMenuAction;
            final String action=chosenAction==CampaignMenuState.LOAD ? "Continue" :
                    chosenAction==CampaignMenuState.NEW_GAME ? "New game" : "Save in Slot "+(slot+1);
            Button choose=addEntryMenuButton(slotPanel,action,
                    () -> chooseCampaignRecord(chosenAction,slot,chosenAction==CampaignMenuState.LOAD ? selectedKind : CampaignMenuState.MANUAL,shown),false);
            choose.setContentDescription((chosenAction==CampaignMenuState.LOAD ? "Continue Slot " :
                    chosenAction==CampaignMenuState.NEW_GAME ? "New game in Slot " : "Save in Slot ")+(slot+1));
            boolean checked=shown!=null && shown.status(slot,0)>=CampaignMenuState.EMPTY && shown.status(slot,1)>=CampaignMenuState.EMPTY;
            boolean writable=shown!=null && (shown.status(slot,0)==CampaignMenuState.EMPTY || shown.status(slot,0)==CampaignMenuState.VALID);
            choose.setEnabled(ready && checked && (chosenAction==CampaignMenuState.LOAD ? selectedKind>=0 :
                    chosenAction==CampaignMenuState.NEW_GAME ? shown.canStartNewGame(slot) : (shown.canSaveLatest && writable)));
        }
        if(campaignLocalMessage!=null || (shown!=null && (shown.error!=0 || shown.phase==CampaignMenuState.FAILED || shown.hasUnreadable()))) {
            Button refresh=addEntryMenuButton(panel,"Try again",
                    () -> sendCampaignRequest(CampaignMenuState.REFRESH,0,0),false);
            refresh.setEnabled(campaignConfigured && !campaignLoadedReady && !campaignBusy() && (shown==null || !shown.pending()));
        }
        addEntryMenuButton(panel,campaignBusy() || (shown!=null && shown.pending()) ? "Cancel" : "Back",
                this::backFromCampaignMenu,false);
        attachPanel(panel,wideSlots?760:520);
    }

    private void chooseCampaignRecord(int action,int slot,int kind,CampaignMenuState shown) {
        if(!isMenuRuntimeReady() || !campaignMenuVisible || action!=campaignMenuAction || !campaignPublicationValid || shown==null || shown!=campaignState || campaignBusy() || shown.pending() ||
                !shown.current(surfaceRequestGeneration)) return;
        if(shown.error!=0 || slot<0 || slot>2 || kind<0 || kind>1) return;
        if(action==CampaignMenuState.LOAD && (shown.status(slot,kind)!=CampaignMenuState.VALID || shown.selectedKind(slot)!=kind)) return;
        if(action==CampaignMenuState.SAVE_MANUAL && (!shown.canSaveLatest ||
                (shown.status(slot,0)!=CampaignMenuState.EMPTY && shown.status(slot,0)!=CampaignMenuState.VALID))) return;
        if(action==CampaignMenuState.NEW_GAME && !shown.canStartNewGame(slot))return;
        boolean confirm=action==CampaignMenuState.NEW_GAME ? shown.occupied(slot) :
                action==CampaignMenuState.SAVE_MANUAL && shown.occupied(slot);
        if(!confirm) { sendCampaignRequest(action,slot,kind); return; }
        dismissCampaignConfirmation();
        final long generation=surfaceRequestGeneration;
        final AlertDialog dialog=new AlertDialog.Builder(this)
                .setTitle(action==CampaignMenuState.NEW_GAME ? "New game in Slot "+(slot+1)+"?" : "Replace save in Slot "+(slot+1)+"?")
                .setMessage(action==CampaignMenuState.NEW_GAME ?
                        "New progress is saved at checkpoints. Your previous checkpoint is kept until then." :
                        "Save your latest checkpoint in Slot "+(slot+1)+"?")
                .setNegativeButton("Cancel",(d,w) -> {})
                .setPositiveButton(action==CampaignMenuState.NEW_GAME ? "Start new game" : "Replace save",null).create();
        campaignConfirmation=dialog;
        dialog.setOnDismissListener(d -> { if(campaignConfirmation==d) campaignConfirmation=null; });
        dialog.show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(view -> {
            boolean current=campaignConfirmation==dialog && dialog.isShowing() && campaignMenuVisible && resumed &&
                    generation==surfaceRequestGeneration && !campaignBusy() && campaignState==shown;
            dismissCampaignConfirmation();
            if(current) sendCampaignRequest(action,slot,kind);
        });
        installControllerDialog(dialog);
        Button keep=dialog.getButton(AlertDialog.BUTTON_NEGATIVE);
        keep.setFocusableInTouchMode(true);
        keep.requestFocus();
    }

    private void dismissCampaignConfirmation() {
        final AlertDialog dialog=campaignConfirmation;
        campaignConfirmation=null;
        if(dialog!=null) { if(controllerDialog==dialog) controllerDialog=null; dialog.dismiss(); }
    }

    private void sendCampaignRequest(int action,int slot,int kind) {
        if(campaignDestroyed || !resumed || surfaceRequestGeneration<=0 || !campaignConfigured) return;
        if(action!=CampaignMenuState.CANCEL && campaignBusy()) return;
        long request=0;
        try { request=ProbeBridge.requestCampaign(action,slot,kind,surfaceRequestGeneration); }
        catch(RuntimeException | LinkageError unavailable) { /* Keep the old publication and show failure. */ }
        if(request==0) campaignLocalMessage="The request was not accepted. The game remains paused.";
        else {
            campaignRequest=request;
            campaignAction=action;
            campaignLocalMessage=null;
            if(action==CampaignMenuState.LOAD || action==CampaignMenuState.NEW_GAME) campaignLoadedReady=false;
            if(campaignFromDeath && action==CampaignMenuState.LOAD) {
                campaignDeathLoadRequest=request;
                campaignDeathLoadCommitted=false;
                campaignReturnToDeathWhenSettled=false;
            }
        }
        renderCampaignMenu();
    }

    private void pollCampaignMenu() {
        if(!resumed || campaignDestroyed) return;
        CampaignMenuState state=null;
        try { state=CampaignMenuState.decode(ProbeBridge.getCampaignState()); }
        catch(RuntimeException | LinkageError unavailable) { /* Native API absent: visible unavailable, never success. */ }
        if(state==null || !state.current(surfaceRequestGeneration)) {
            if(confirmedRetryPending) {
                failConfirmedRetry(CAMPAIGN_SURFACE_UNAVAILABLE);
                return;
            }
            boolean wasValid=campaignPublicationValid;
            campaignPublicationValid=false;
            campaignLoadedReady=false;
            if(campaignLocalMessage==null || wasValid) {
                campaignLocalMessage=CAMPAIGN_SURFACE_UNAVAILABLE;
                renderCampaignMenu();
            }
            return;
        }
        if(campaignState!=null && campaignState.surfaceGeneration==state.surfaceGeneration &&
                state.revision<campaignState.revision) return;
        final boolean changed=!campaignPublicationValid || campaignState==null || campaignState.revision!=state.revision ||
                campaignState.surfaceGeneration!=state.surfaceGeneration;
        if(!changed) state=campaignState;
        campaignPublicationValid=true;
        campaignState=state;
        if(confirmedRetryPending) {
            if(campaignAction==CampaignMenuState.CANCEL && campaignRequest>confirmedRetryRequestFloor &&
               state.ackRequest==campaignRequest && !state.pending() && !state.presented) {
                failConfirmedRetry(state.message());return;
            }
            if(state.confirmedRetry && state.ackRequest>confirmedRetryRequestFloor &&
               state.lastOperation==CampaignMenuState.LOAD) {
                campaignRequest=state.ackRequest;campaignAction=CampaignMenuState.LOAD;
                campaignDeathLoadRequest=state.ackRequest;
                if(state.error!=0 || state.phase==CampaignMenuState.FAILED ||
                   state.phase==CampaignMenuState.READY || state.phase==CampaignMenuState.UNAVAILABLE) {
                    failConfirmedRetry(state.message());return;
                }
            } else {
                if(SystemClock.uptimeMillis()-confirmedRetryStarted>=60000L)
                    failConfirmedRetry("Checkpoint retry did not become ready. The game remains paused.");
                return; // An older load/Alive publication cannot complete this retry.
            }
        }
        if(campaignFromDeath && campaignDeathLoadRequest>0 && state.ackRequest>=campaignDeathLoadRequest &&
                state.lastOperation==CampaignMenuState.LOAD &&
                (state.phase==CampaignMenuState.REBASE || state.phase==CampaignMenuState.PRESENTING ||
                        (state.phase==CampaignMenuState.SUCCESS && state.presented))) campaignDeathLoadCommitted=true;
        if(campaignFromDeath && !campaignDeathLoadCommitted &&
                ((campaignReturnToDeathWhenSettled && state.ackRequest==campaignRequest && !state.pending()) ||
                 (campaignDeathLoadRequest>0 && state.ackRequest>=campaignDeathLoadRequest &&
                        state.lastOperation==CampaignMenuState.LOAD && state.phase==CampaignMenuState.FAILED))) {
            campaignDeathMessage=state.error==0 ? null : state.message();
            returnToDeathFromCampaign();
            return;
        }
        if(CAMPAIGN_SURFACE_UNAVAILABLE.equals(campaignLocalMessage) && state.error==0 &&
                (state.phase==CampaignMenuState.READY || state.phase==CampaignMenuState.SUCCESS))
            campaignLocalMessage=null;

        if(state.phase!=CampaignMenuState.SUCCESS || state.lastOperation!=CampaignMenuState.LOAD ||
                state.error!=0 || !state.presented) campaignLoadedReady=false;
        if(state.phase==CampaignMenuState.REBASE &&
                (campaignAcknowledgedToken!=state.rebaseToken || campaignAcknowledgedGeneration!=state.surfaceGeneration) &&
                (campaignRebaseAttemptToken!=state.rebaseToken || campaignRebaseAttemptGeneration!=state.surfaceGeneration ||
                        campaignRebaseAttemptRevision!=state.revision)) {
            campaignRebaseAttemptToken=state.rebaseToken;
            campaignRebaseAttemptGeneration=state.surfaceGeneration;
            campaignRebaseAttemptRevision=state.revision;
            rebaseCampaignInput(state);
            try {
                if(ProbeBridge.acknowledgeCampaignInput(state.rebaseToken,state.surfaceGeneration)) {
                    campaignAcknowledgedToken=state.rebaseToken;
                    campaignAcknowledgedGeneration=state.surfaceGeneration;
                }
            } catch(RuntimeException | LinkageError unavailable) {
                campaignLocalMessage="The game could not finish loading. It is still paused.";
            }
        }
        if(state.completes(campaignRequest,campaignAction,surfaceRequestGeneration)) {
            final int operation=campaignAction;
            campaignRequest=0;
            campaignLocalMessage=null;
            if(operation==CampaignMenuState.NEW_GAME && campaignMenuVisible) {
                rebaseCampaignInput(state);
                campaignMenuVisible=false;
                showEntryMenu(false);
                beginPreparedEntryPlay();
                return;
            }
            if(operation==CampaignMenuState.LOAD) {
                campaignLoadedReady=true;
                // Only the current deliberate Load auto-enters. Interrupted or
                // cancelled post-commit recovery retains an explicit Continue.
                if(campaignMenuVisible && resumed && campaignAcknowledgedGeneration==state.surfaceGeneration &&
                   campaignAcknowledgedToken!=0 && campaignAcknowledgedToken==state.rebaseToken) {
                    resumeLoadedCampaign();
                    if(!campaignMenuVisible)return;
                }
            }
        } else if(state.ackRequest==campaignRequest && !state.pending() &&
                  !(campaignAction==CampaignMenuState.LOAD && state.phase==CampaignMenuState.SUCCESS && state.error==0 && !state.presented)) {
            campaignRequest=0;
        }
        // An interrupted post-commit load still needs an explicit Resume after native rebase/presentation.
        if(state.phase==CampaignMenuState.SUCCESS && state.error==0 && state.lastOperation==CampaignMenuState.LOAD && state.presented &&
                campaignAcknowledgedGeneration==state.surfaceGeneration && campaignAcknowledgedToken!=0 &&
                state.rebaseToken==campaignAcknowledgedToken &&
                (campaignRequest==0 || state.ackRequest==campaignRequest)) {
            campaignLoadedReady=true;
            campaignLocalMessage=null;
        }
        if(confirmedRetryPending && campaignLoadedReady &&
           campaignAcknowledgedGeneration==state.surfaceGeneration && campaignAcknowledgedToken!=0 &&
           state.rebaseToken==campaignAcknowledgedToken) {
            // resumeLoadedCampaign also verifies a living restored player. Only
            // this owner-started confirmed retry auto-resumes; manual Load does not.
            resumeLoadedCampaign();
        }
        if(changed) { if(!state.pending()) dismissCampaignConfirmation(); renderCampaignMenu(); }
    }

    private void rebaseCampaignInput(CampaignMenuState state) {
        // Publish the absolute camera and a neutral, paused input sample before native owner acknowledgement.
        setGameplayPaused(true);
        clearTouchState();
        stopChapterAmbience();
        ++delayedGameplayFeedbackGeneration;
        stopPrivateLichRevivalAudio();
        clearVerticalProofFeedbackSelection();
        suspendAndResetWaterfall();
        stopChapterVoice();
        chapterSubtitleGeneration=Long.MIN_VALUE;
        chapterDialogueSkipPendingGeneration=Long.MIN_VALUE;
        if(chapterSubtitlePanel!=null) chapterSubtitlePanel.setVisibility(View.GONE);
        cancelCombatTeachingPromptPoll(); clearCombatTeachingPrompt();
        if(vibrator!=null) vibrator.cancel();
        viewControls[0]=state.yaw; viewControls[1]=state.pitch;
        pushViewControls();
    }

    private void backFromCampaignMenu() {
        dismissCampaignConfirmation();
        if(campaignBusy() || (campaignState!=null && campaignState.pending())) {
            if(campaignFromDeath && !campaignDeathLoadCommitted) campaignReturnToDeathWhenSettled=true;
            sendCampaignRequest(CampaignMenuState.CANCEL,0,0);
            campaignLocalMessage="Cancellation requested. The game remains paused; checking the outcome…";
            renderCampaignMenu();
            return;
        }
        if(campaignFromDeath) {
            if(campaignDeathLoadCommitted) {
                campaignLocalMessage="The checkpoint is loaded. Choose Resume after restoration finishes.";
                renderCampaignMenu();
            } else returnToDeathFromCampaign();
            return;
        }
        if(campaignLoadedReady) { resumeLoadedCampaign(false); return; }
        campaignMenuVisible=false;
        campaignRequest=0;
        handler.removeCallbacks(refreshCampaignMenu);
        showMainMenu(false);
    }

    private void returnToDeathFromCampaign() {
        campaignMenuVisible=false;
        campaignRequest=0;
        campaignLoadedReady=false;
        campaignReturnToDeathWhenSettled=false;
        handler.removeCallbacks(refreshCampaignMenu);
        renderDeathOverlay();
    }

    private void resumeLoadedCampaign() { resumeLoadedCampaign(true); }

    private void resumeLoadedCampaign(boolean resume) {
        if(!campaignLoadedReady || campaignBusy() || !campaignPublicationValid || campaignState==null || !campaignState.current(surfaceRequestGeneration) ||
                campaignState.phase!=CampaignMenuState.SUCCESS || campaignState.lastOperation!=CampaignMenuState.LOAD ||
                campaignState.error!=0 || !campaignState.presented) return;
        if(campaignFromDeath) {
            if(!resume) return;
            final int life;
            final long vitality;
            try { life=ProbeBridge.getPlayerLifePhase(); vitality=ProbeBridge.getPlayerVitalityState(); }
            catch(RuntimeException | LinkageError unavailable) { return; }
            final int current=(int)vitality, maximum=(int)((vitality>>>32)&0x7fffffffL);
            if(life!=PLAYER_ALIVE || current<=0 || maximum<=0 || current>maximum) {
                campaignLocalMessage="Waiting for the restored living player. The game remains paused.";
                renderCampaignMenu();
                return;
            }
            rebaseCampaignInput(campaignState);
            deathOverlayVisible=false;
            retryPending=false;
            lastPlayerLifePhase=life;
            updateVitalityHud(current,maximum,vitality<0);
            campaignFromDeath=false;
            campaignDeathLoadCommitted=false;
            campaignDeathMessage=null;
        }
        confirmedRetryPending=false;
        campaignMenuVisible=false; campaignRequest=0; campaignLoadedReady=false;
        entryPlayRequested=false; entryMenuEnabled=false; entryMenuSidePage=false; firstMenu=false;
        handler.removeCallbacks(refreshEntryMenu);
        handler.removeCallbacks(refreshCampaignMenu);
        try { ProbeBridge.setEntryMenu(false,false,isReducedMotionEnabled(),false,surfaceRequestGeneration); }
        catch(RuntimeException | LinkageError unavailable) { /* Native load gate keeps the game paused if unavailable. */ }
        if(resume) hideMenu(); else showMainMenu(false);
    }

    private void requestEntryPlay() {
        if (!entryMenuEnabled || entryPlayRequested || openingBenchmarkPending() || !isMenuRuntimeReady()) return;
        showCampaignMenu(CampaignMenuState.NEW_GAME);
    }

    private void beginPreparedEntryPlay() {
        if (!entryMenuEnabled || entryPlayRequested || openingBenchmarkPending()) return;
        playSound("ui_select", 0.18f);
        entryMenuSidePage = false;
        entryMenuFailed = false;
        entryPlayRequested = true;
        applyEntryMenuAvailability(null);
        publishEntryMenuState();
    }

    private void cancelPendingEntryPlay() {
        if (!EntryMenuState.shouldCancelPendingPlayOnBack(entryMenuEnabled, entryPlayRequested)) return;
        entryPlayRequested = false;
        entryMenuFailed = false;
        if (entryMenuPanel != null) entryMenuPanel.setAlpha(1.0f);
        if (entryMenuStatus != null) entryMenuStatus.setVisibility(View.GONE);
        if (entryPlayButton != null) {
            entryPlayButton.setText(R.string.entry_play);
            entryPlayButton.setOnClickListener(view -> requestEntryPlay());
        }
        applyEntryMenuAvailability(null);
        publishEntryMenuState();
    }

    private void retryEntryPlay() {
        if (!entryMenuEnabled || entryPlayRequested) return;
        entryPlayRequested = false;
        entryMenuFailed = false;
        if (entryMenuStatus != null) entryMenuStatus.setVisibility(View.GONE);
        if (entryPlayButton != null) {
            entryPlayButton.setText(R.string.entry_play);
            entryPlayButton.setOnClickListener(view -> requestEntryPlay());
        }
        publishEntryMenuState();
        handler.postDelayed(() -> {
            if (!entryMenuEnabled || campaignMenuVisible || surfaceRequestGeneration <= 0) return;
            entryPlayRequested = true;
            applyEntryMenuAvailability(null);
            publishEntryMenuState();
        }, 50L);
    }

    private void showEntryMenuFailure(String message) {
        if (entryMenuStatus == null || !entryMenuEnabled) return;
        entryMenuFailed = true;
        entryMenuStatus.setText(message);
        entryMenuStatus.setVisibility(View.VISIBLE);
        if (entryMenuProgress != null) entryMenuProgress.setVisibility(View.GONE);
        if (entryMenuPanel != null) entryMenuPanel.setAlpha(1.0f);
        if (entryPlayButton != null && entryMenuPanel != null && entryPlayButton.getParent() != null) {
            entryPlayButton.setText(R.string.entry_retry);
            entryPlayButton.setOnClickListener(view -> retryEntryPlay());
            entryPlayButton.setEnabled(!entryPlayRequested);
            entryPlayButton.setVisibility(View.VISIBLE);
        }
        if (entrySettingsButton != null) { entrySettingsButton.setEnabled(true); entrySettingsButton.setVisibility(View.VISIBLE); }
        if (entryMoreButton != null) { entryMoreButton.setEnabled(true); entryMoreButton.setVisibility(View.VISIBLE); }
    }

    private void updateEntryMenuPresentation(EntryMenuState state) {
        if (entryMenuPanel == null) return;
        if (state.phase == EntryMenuState.PHASE_FAILURE) {
            showEntryMenuFailure(getString(R.string.entry_menu_failed));
            return;
        }
        if (entryMenuStatus != null) {
            if (state.phase == EntryMenuState.PHASE_LOADING) {
                entryMenuStatus.setText(R.string.entry_menu_loading);
                entryMenuStatus.setVisibility(View.VISIBLE);
            } else if (!entryMenuFailed && entryMenuStatus.getVisibility() == View.VISIBLE) {
                entryMenuStatus.setVisibility(View.GONE);
            }
        }
        if (entryMenuProgress != null) entryMenuProgress.setVisibility(
                state.phase == EntryMenuState.PHASE_LOADING ? View.VISIBLE : View.GONE);
        entryMenuPanel.setAlpha(state.phase == EntryMenuState.PHASE_LOADING ? 1.0f :
                entryPlayRequested ? Math.max(0.0f, 1.0f - state.fadePermille / 1000.0f) : 1.0f);
        applyEntryMenuAvailability(state);
    }

    private void applyEntryMenuAvailability(EntryMenuState state) {
        if(state!=null && state.isEntryPresented(surfaceRequestGeneration) && state.phase==EntryMenuState.PHASE_IDLE)
            entryMenuAdmittedGeneration=surfaceRequestGeneration;
        final boolean busy = entryPlayRequested || openingBenchmarkPending() || !isMenuRuntimeReady();
        if (entryPlayButton != null) { entryPlayButton.setEnabled(!busy); entryPlayButton.setVisibility(busy ? View.GONE : View.VISIBLE); }
        if (entrySettingsButton != null) { entrySettingsButton.setEnabled(!busy); entrySettingsButton.setVisibility(busy ? View.GONE : View.VISIBLE); }
        if (entryMoreButton != null) { entryMoreButton.setEnabled(!busy); entryMoreButton.setVisibility(busy ? View.GONE : View.VISIBLE); }
        if(openingBenchmarkButton!=null) openingBenchmarkButton.setEnabled(!busy && canRequestOpeningBenchmark());
        if(openingBenchmarkProvisionalButton!=null) openingBenchmarkProvisionalButton.setEnabled(!busy && canRequestOpeningBenchmark());
        if (entryPlayButton != null && state != null && state.phase != EntryMenuState.PHASE_FAILURE)
            entryPlayButton.setText(R.string.entry_play);
    }

    private void openSamfa12Website() {
        playSound("ui_select", 0.18f);
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("https://samfa12.com/")));
        } catch (final RuntimeException error) {
            Log.e(TAG, "Failed to open Samfa12.com.", error);
            Toast.makeText(this, R.string.website_open_failed, Toast.LENGTH_LONG).show();
        }
    }

    private boolean requestInteractiveBenchmark() {
        try {
            if (ProbeBridge.requestBenchmarkWithSummaryId(UUID.randomUUID().toString(), Build.MODEL)) return true;
        } catch (RuntimeException | LinkageError unavailable) { /* Optional statistics cannot block the run. */ }
        return ProbeBridge.requestBenchmark(); // Native readiness/busy guards still apply.
    }

    private static OpeningBenchmarkState readOpeningBenchmarkOwner() {
        try { return OpeningBenchmarkState.decode(ProbeBridge.getOpeningBenchmarkState()); }
        catch(RuntimeException | LinkageError unavailable) { return null; }
    }

    private void selectOpeningBenchmarkRecovery(Bundle saved) {
        final OpeningBenchmarkClient bundled=OpeningBenchmarkClient.restore(saved),fallback=openingBenchmarkClientFallback;
        openingBenchmarkRecoveryLaunch=OpeningBenchmarkClient.saved(saved) || fallback!=null;
        if(!openingBenchmarkRecoveryLaunch)return;
        final OpeningBenchmarkState owner=readOpeningBenchmarkOwner();
        // Prefer the exact in-process LayoutParams copy; a stale/reconstituted
        // Bundle must not hide a matching same-process checkpoint.
        openingBenchmarkRecoveryClient=fallback!=null && fallback.matches(owner)?fallback:
            bundled!=null && bundled.matches(owner)?bundled:bundled!=null?bundled:fallback;
        openingBenchmarkRecoveryRejected=openingBenchmarkRecoveryClient==null || owner==null ||
            (!openingBenchmarkRecoveryClient.matches(owner) && owner.phase!=OpeningBenchmarkState.IDLE);
    }

    private void retainOpeningBenchmarkClient() {
        if(!openingBenchmarkPending())return;
        if(openingBenchmarkProvisional && openingBenchmarkOutput==null && openingBenchmarkRecoveryClient==null)return;
        openingBenchmarkRecoveryClient=new OpeningBenchmarkClient(openingBenchmarkRequest,openingBenchmarkRequestGeneration,
            openingBenchmarkProvisional,openingBenchmarkOutput!=null?openingBenchmarkOutput.originalLayout():
                openingBenchmarkRecoveryClient==null?null:openingBenchmarkRecoveryClient.originalLayout());
        if(openingBenchmarkRecoveryClient.matches(readOpeningBenchmarkOwner()))openingBenchmarkClientFallback=openingBenchmarkRecoveryClient;
    }

    private void clearOpeningBenchmarkClient() {
        final OpeningBenchmarkClient stale=openingBenchmarkRecoveryClient;
        if(stale!=null && openingBenchmarkClientFallback!=null &&
                stale.request==openingBenchmarkClientFallback.request && stale.origin==openingBenchmarkClientFallback.origin)
            openingBenchmarkClientFallback=null;
        openingBenchmarkRecoveryClient=null;
    }

    private void restoreOpeningBenchmarkLayout() {
        final FrameLayout.LayoutParams original=openingBenchmarkRecoveryClient==null?null:openingBenchmarkRecoveryClient.originalLayout();
        if(original!=null) { surfaceView.setLayoutParams(original);surfaceView.getHolder().setSizeFromLayout(); }
    }

    private void rejectOpeningBenchmarkRecovery() {
        openingBenchmarkRecoveryRejected=true;
        openingBenchmarkRequest=openingBenchmarkRequestGeneration=0;
        openingBenchmarkOutput=null;benchmarkRunning=false;entryPlayRequested=false;
        handler.removeCallbacks(refreshOpeningBenchmark);
        showOpeningBenchmarkRecoveryBlocked();
    }

    private void recoverOpeningBenchmarkClient() {
        if(!openingBenchmarkRecoveryLaunch)return;
        if(resumed || surfaceRequestGeneration!=0){rejectOpeningBenchmarkRecovery();return;}
        final OpeningBenchmarkState owner=readOpeningBenchmarkOwner();
        if(openingBenchmarkRecoveryClient==null || owner==null ||
                (!openingBenchmarkRecoveryClient.matches(owner) && owner.phase!=OpeningBenchmarkState.IDLE)) {
            rejectOpeningBenchmarkRecovery();return; // Never resize/cancel/start a different live owner.
        }
        openingBenchmarkRecoveryRejected=false;
        if(owner.phase==OpeningBenchmarkState.IDLE) {
            restoreOpeningBenchmarkLayout();clearOpeningBenchmarkClient();
            // Fresh-process startup uses confirmed preferences as usual, after
            // the stale client is discarded. Nothing is written to preferences.
            applyCombatTeachingOptions(CombatTeachingPreferences.read(preferences));
            ProbeBridge.resetRtSceneTuning();setNativeGraphics(graphicsConfirmed);
            return;
        }
        final OpeningBenchmarkClient client=openingBenchmarkRecoveryClient;
        openingBenchmarkRequest=client.request;openingBenchmarkRequestGeneration=client.origin;
        openingBenchmarkProvisional=client.provisional;
        openingBenchmarkRecovered=true;openingBenchmarkCancelRequested=true;
        openingBenchmarkRecoveredComplete=owner.phase==OpeningBenchmarkState.COMPLETE;
        benchmarkRunning=true;entryMenuEnabled=true;entryPlayRequested=false;
        // Cancellation is issued before any lifecycle start/resume; recovery
        // never resumes measurement, even if the saved run had been running.
        cancelOpeningBenchmarkRequest();
        // This Activity's recreated holder has no native owner yet. Establish
        // the original layout before first start, including a completion race.
        // Later polls may only observe it or execute the drained native command.
        restoreOpeningBenchmarkLayout();
        if(!openingBenchmarkRecoveredComplete && client.provisional)
            openingBenchmarkOutput=new OpeningBenchmarkOutput(client.request,client.origin,client.originalLayout(),true);
    }

    private void showOpeningBenchmarkRecoveryBlocked() {
        menuVisible=true;entryPlayRequested=false;
        if(menuScrim!=null){menuScrim.removeAllViews();menuScrim.setVisibility(View.GONE);}
        for(View view:new View[]{menuButton,attackButton,parryButton,dodgeButton,runButton,crouchButton,interactButton,
                toggleHeldLightPoseButton,vitalityStatus,flaskPanel,developerOverlay,diagnosticsPanel})if(view!=null)view.setVisibility(View.GONE);
        if(rtStatus!=null){rtStatus.setVisibility(View.VISIBLE);rtStatus.setText(
            "Benchmark recovery could not identify its renderer owner. No surface or other run was changed. Close this screen and reopen after that run ends.");}
    }

    private boolean openingBenchmarkPending() { return openingBenchmarkRequest>0; }

    private boolean canRequestOpeningBenchmark() {
        if(openingBenchmarkRecoveryRejected || !entryMenuEnabled || entryPlayRequested || openingBenchmarkPending() || benchmarkRunning || !resumed ||
                surfaceRequestGeneration<=0 || benchmarkAutomationId!=null || campaignMenuVisible || campaignRequest!=0 ||
                (campaignState!=null && (campaignState.activeSlot>=0 || campaignState.pending())) ||
                graphicsVisible || graphicsSceneRestoring || diagnosticsVisible || playtestReportVisible || rtLabVisible) return false;
        try {
            final EntryMenuState state=EntryMenuState.decode(ProbeBridge.getEntryMenuState());
            return state!=null && state.isEntryPresented(surfaceRequestGeneration);
        } catch(RuntimeException | LinkageError unavailable) { return false; }
    }

    private void requestOpeningCustomBenchmark() {
        requestOpeningBenchmark(false);
    }

    private void requestOpeningProvisionalBenchmark() {
        requestOpeningBenchmark(true);
    }

    private void requestOpeningBenchmark(boolean provisional) {
        if(!canRequestOpeningBenchmark()) return;
        final FrameLayout.LayoutParams original=provisional?OpeningBenchmarkOutput.snapshot(surfaceView):null;
        if(provisional && original==null) {
            Toast.makeText(this,R.string.benchmark_standard_unavailable,Toast.LENGTH_LONG).show(); return;
        }
        final long origin=surfaceRequestGeneration,request;
        try { request=ProbeBridge.requestOpeningBenchmarkWithSummaryId(origin,provisional,
                UUID.randomUUID().toString(),Build.MODEL); }
        catch(RuntimeException | LinkageError unavailable) {
            Toast.makeText(this,provisional?getString(R.string.benchmark_standard_unavailable):getString(R.string.benchmark_unavailable),Toast.LENGTH_LONG).show(); return;
        }
        if(request<=0) { Toast.makeText(this,provisional?getString(R.string.benchmark_standard_unavailable):getString(R.string.benchmark_unavailable),Toast.LENGTH_LONG).show(); return; }
        openingBenchmarkRequest=request; openingBenchmarkRequestGeneration=origin;
        openingBenchmarkProvisional=provisional;
        openingBenchmarkOutput=provisional?new OpeningBenchmarkOutput(request,origin,original):null;
        openingBenchmarkRecovered=openingBenchmarkRecoveredComplete=false;
        retainOpeningBenchmarkClient();
        openingBenchmarkCancelRequested=openingBenchmarkBlocked=false;
        benchmarkRunning=true; latestBenchmarkReport="";
        entryPlayRequested=false; entryMenuFailed=false;
        closeBenchmarkSummaryReview();
        clearTouchState();
        playSound("ui_select",.18f);
        showOpeningBenchmarkProgress();
        handler.removeCallbacks(refreshEntryMenu);
        handler.removeCallbacks(refreshOpeningBenchmark);
        handler.post(refreshOpeningBenchmark);
    }

    private void cancelOpeningBenchmarkRequest() {
        if(openingBenchmarkRecoveryRejected || !openingBenchmarkPending()) return;
        openingBenchmarkCancelRequested=true;
        final OpeningBenchmarkState owner=readOpeningBenchmarkOwner();
        if(owner==null || !owner.matches(openingBenchmarkRequest,openingBenchmarkRequestGeneration))return;
        try { ProbeBridge.cancelOpeningBenchmark(openingBenchmarkRequest,openingBenchmarkRequestGeneration); }
        catch(RuntimeException | LinkageError unavailable) { /* Native surface retirement also cancels this owner. */ }
        // The owner may already have replaced apply with restore; observing the
        // current command prevents an old callback from acknowledging either.
        observeOpeningBenchmarkOutput(openingBenchmarkOutput==null?null:openingBenchmarkOutput.current());
    }

    private void pollOpeningBenchmarkOutput() {
        if(openingBenchmarkOutput==null || !openingBenchmarkPending())return;
        final OpeningBenchmarkState owner=readOpeningBenchmarkOwner();
        if(owner==null || !owner.matches(openingBenchmarkRequest,openingBenchmarkRequestGeneration))return;
        final OpeningBenchmarkOutput.Command command;
        try { command=OpeningBenchmarkOutput.Command.decode(ProbeBridge.getOpeningBenchmarkOutputState()); }
        catch(RuntimeException | LinkageError unavailable) { cancelOpeningBenchmarkRequest();return; }
        if(command==null)return;
        if(openingBenchmarkOutput.begin(command,surfaceRequestGeneration,openingBenchmarkCancelRequested,surfaceView)) {
            // A holder already at the requested dimensions may emit no resize
            // callback. This posted check still observes real layout and buffer.
            surfaceView.post(() -> observeOpeningBenchmarkOutput(command,true));
        }
        observeOpeningBenchmarkOutput(command);
    }

    private void observeOpeningBenchmarkOutput(OpeningBenchmarkOutput.Command expected) {
        observeOpeningBenchmarkOutput(expected,false);
    }

    private void observeOpeningBenchmarkOutput(OpeningBenchmarkOutput.Command expected,boolean layoutOrPosted) {
        if(expected==null || openingBenchmarkOutput==null || !openingBenchmarkPending() || surfaceView==null)return;
        try {
            final OpeningBenchmarkState owner=readOpeningBenchmarkOwner();
            if(owner==null || !owner.matches(openingBenchmarkRequest,openingBenchmarkRequestGeneration))return;
            final OpeningBenchmarkOutput.Command current=OpeningBenchmarkOutput.Command.decode(ProbeBridge.getOpeningBenchmarkOutputState());
            if(!expected.same(current))return; // Stale posted work/callback/command cannot ACK a successor.
            if(layoutOrPosted)openingBenchmarkOutput.observedLayoutOrPost(current);
            final SurfaceHolder holder=surfaceView.getHolder();
            final Rect frame=holder.getSurfaceFrame();
            final int width=frame==null?0:frame.width(),height=frame==null?0:frame.height();
            final Surface surface=holder.getSurface();
            final OpeningBenchmarkOutput.Ack ack=openingBenchmarkOutput.observe(current,surfaceRequestGeneration,
                openingBenchmarkCancelRequested || !resumed,surfaceView,surface!=null && surface.isValid(),width,height);
            if(ack==null)return;
            final OpeningBenchmarkState ackOwner=readOpeningBenchmarkOwner();
            if(ackOwner==null || !ackOwner.matches(current.request,current.origin))return;
            ProbeBridge.ackOpeningBenchmarkOutput(current.request,current.origin,current.generation,current.sequence,
                ack.success,ack.width,ack.height,ack.layoutRestoredOrAspectPreserved);
            openingBenchmarkOutput.acknowledged(ack);
        } catch(RuntimeException | LinkageError unavailable) {
            // Keep the layout snapshot and existing cancellation until a native
            // restore command can be acknowledged on a current surface.
            openingBenchmarkCancelRequested=true;
            try {
                final OpeningBenchmarkState owner=readOpeningBenchmarkOwner();
                if(owner!=null && owner.matches(openingBenchmarkRequest,openingBenchmarkRequestGeneration)) {
                    ProbeBridge.cancelOpeningBenchmark(openingBenchmarkRequest,openingBenchmarkRequestGeneration);
                }
            }
            catch(RuntimeException | LinkageError ignored) { /* Native retirement also cancels the request. */ }
        }
    }

    private String openingBenchmarkLabel() {
        return openingBenchmarkProvisional?getString(R.string.benchmark_standard):"Custom benchmark (unranked)";
    }

    private void showOpeningBenchmarkProgress() {
        if(!openingBenchmarkPending()) return;
        menuVisible=false; benchmarkReportVisible=false; diagnosticsVisible=false;
        entryPlayRequested=false;
        if(menuScrim!=null) { menuScrim.removeAllViews(); menuScrim.setVisibility(View.GONE); }
        for(View action:new View[]{menuButton,attackButton,parryButton,dodgeButton,runButton,crouchButton,vitalityStatus,flaskPanel,developerOverlay})
            if(action!=null) action.setVisibility(View.GONE);
        if(diagnosticsPanel!=null) diagnosticsPanel.setVisibility(View.GONE);
        if(rtStatus!=null) {
            rtStatus.setVisibility(View.VISIBLE);
            updateBenchmarkProgress(openingBenchmarkLabel(),openingBenchmarkBlocked ?
                "Benchmark stopped. Could not return to the opening menu. Close and reopen The Horde." :
                openingBenchmarkCancelRequested ? "Returning to opening menu..." : getString(R.string.benchmark_starting));
        }
        // This leaves campaign Play disabled. The native benchmark owner alone
        // advances Showcase and requires a fresh Entry frame before releasing UI.
        if(resumed) setGameplayPaused(openingBenchmarkBlocked || openingBenchmarkCancelRequested);
    }

    private void pollOpeningBenchmark() {
        if(!openingBenchmarkPending()) return;
        pollOpeningBenchmarkOutput(); // Restore commands must also run during RETURNING.
        final OpeningBenchmarkState state;
        try { state=OpeningBenchmarkState.decode(ProbeBridge.getOpeningBenchmarkState()); }
        catch(RuntimeException | LinkageError unavailable) { cancelOpeningBenchmarkRequest(); return; }
        if(state==null || !state.matches(openingBenchmarkRequest,openingBenchmarkRequestGeneration)) return;
        if(state.phase==OpeningBenchmarkState.BLOCKED) {
            if(!openingBenchmarkBlocked) {
                openingBenchmarkBlocked=true;
                showOpeningBenchmarkProgress();
            }
            return; // Never present Entry as restored from an unproved owner.
        }
        if(openingBenchmarkRecovered && !openingBenchmarkRecoveredComplete && state.phase==OpeningBenchmarkState.COMPLETE &&
                state.entryPresented && state.surfaceGeneration!=surfaceRequestGeneration) {
            // Completion may race Activity replacement before its new surface
            // binds. Native Complete cannot issue a new-generation output ACK.
            openingBenchmarkRecoveredComplete=true;openingBenchmarkOutput=null;
        }
        boolean returned=state.returnedToEntry(openingBenchmarkRequest,openingBenchmarkRequestGeneration,surfaceRequestGeneration);
        if(openingBenchmarkRecoveredComplete && state.phase==OpeningBenchmarkState.COMPLETE && state.entryPresented) {
            // Complete's old native generation is deliberately left untouched.
            // This is a new, separate current Entry witness after local policy restore.
            final EntryMenuState entry=EntryMenuState.decode(ProbeBridge.getEntryMenuState());
            returned=entry!=null && entry.isEntryPresented(surfaceRequestGeneration) && recoveredOpeningLayoutPresented();
        }
        if(!returned) {
            if(rtStatus!=null && state.phase==OpeningBenchmarkState.RETURNING)
                updateBenchmarkProgress(openingBenchmarkLabel(),"Returning to opening menu...");
            if(rtStatus!=null && !openingBenchmarkCancelRequested && state.phase==OpeningBenchmarkState.RUNNING) {
                final String progress=ProbeBridge.getBenchmarkProgress();
                if(!progress.isEmpty()) updateBenchmarkProgress(openingBenchmarkLabel(),progress);
            }
            return;
        }
        if(openingBenchmarkOutput!=null && !openingBenchmarkOutput.canRelease())return;
        final boolean completed=!openingBenchmarkRecovered && state.result==OpeningBenchmarkState.SUCCEEDED;
        final boolean unavailable=state.result==OpeningBenchmarkState.UNAVAILABLE;
        openingBenchmarkRequest=openingBenchmarkRequestGeneration=0;
        openingBenchmarkCancelRequested=openingBenchmarkBlocked=false;
        openingBenchmarkOutput=null; openingBenchmarkProvisional=false;
        clearOpeningBenchmarkClient();openingBenchmarkRecovered=openingBenchmarkRecoveredComplete=false;
        benchmarkRunning=false; setBenchmarkStatusExpanded(false); entryMenuEnabled=true; entryMenuSidePage=false; entryPlayRequested=false;
        handler.removeCallbacks(refreshOpeningBenchmark);
        if(openingBenchmarkRecoveryStoragePending){openingBenchmarkRecoveryStoragePending=false;configureCampaignStorage();}
        if(completed) {
            latestBenchmarkReport=ProbeBridge.getBenchmarkReport();
            if(latestBenchmarkReport.isEmpty()) latestBenchmarkReport=getString(R.string.benchmark_interrupted);
            showBenchmarkReport(true);
        } else {
            showMainMenu(false);
            Toast.makeText(this,unavailable?getString(R.string.benchmark_standard_unavailable):
                "Benchmark did not complete. Returned to opening menu.",Toast.LENGTH_LONG).show();
        }
    }

    private boolean recoveredOpeningLayoutPresented() {
        if(!openingBenchmarkProvisional)return true;
        if(openingBenchmarkRecoveryClient==null || surfaceView==null || !surfaceView.isLaidOut() || surfaceView.isLayoutRequested())return false;
        final SurfaceHolder holder=surfaceView.getHolder();final Surface surface=holder.getSurface();final Rect frame=holder.getSurfaceFrame();
        return surface!=null && surface.isValid() && frame!=null &&
            OpeningBenchmarkOutput.sameLayout(surfaceView.getLayoutParams(),openingBenchmarkRecoveryClient.originalLayout()) &&
            frame.width()==surfaceView.getWidth() && frame.height()==surfaceView.getHeight() && frame.width()>0 && frame.height()>0;
    }

    private void startBenchmark() {
        playSound("ui_select", 0.18f);
        if (benchmarkAutomationMotionScenario != null) {
            clearTouchState();
            pushViewControls();
        }
        if (ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1 || !(benchmarkAutomationId == null
                ? requestInteractiveBenchmark()
                : benchmarkAutomationMotionScenario != null
                    ? ProbeBridge.requestBenchmarkMotionValidation(
                        benchmarkAutomationId, benchmarkAutomationMotionScenario)
                    : ProbeBridge.requestBenchmarkWithIdAndWorkload(
                        benchmarkAutomationId, benchmarkAutomationWorkload))) {
            Toast.makeText(this, R.string.benchmark_unavailable, Toast.LENGTH_LONG).show();
            return;
        }
        benchmarkRunning = true;
        closeBenchmarkSummaryReview();
        benchmarkAutomationPending = false;
        latestBenchmarkReport = "";
        firstMenu = false;
        hideMenu();
        setBenchmarkStatusExpanded(false);
        menuButton.setVisibility(View.GONE);
        updateBenchmarkProgress(getString(R.string.benchmark_running_label),getString(R.string.benchmark_starting));
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.VISIBLE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        rtStatus.setText(R.string.benchmark_starting);
    }

    // This Release-safe route does not grant any Debug checkpoint or quality control.
    static String benchmarkAutomationRequestId(final Intent intent) {
        if (intent == null || !ACTION_BENCHMARK.equals(intent.getAction())) return null;
        final String id = intent.getStringExtra(EXTRA_BENCHMARK_RUN_ID);
        if (id == null || !id.matches("[A-Za-z0-9_-]{1,64}")) {
            throw new IllegalArgumentException("Benchmark requires a safe, unique run ID.");
        }
        if (intent.getExtras() != null) {
            for (final String key : intent.getExtras().keySet()) {
                if (key != null && (key.startsWith("horde.debug.") || EXTRA_REQUIRE_RAYQUERY_COMPUTE.equals(key))) {
                    throw new IllegalArgumentException("Benchmark and Debug automation cannot be combined.");
                }
            }
        }
        return id;
    }

    static String benchmarkAutomationWorkload(final Intent intent) {
        if (intent == null || !ACTION_BENCHMARK.equals(intent.getAction())) return null;
        benchmarkAutomationRequestId(intent);
        final String motion = benchmarkAutomationMotionScenario(intent);
        if (motion != null) return "motion-" + motion + "-v1";
        if (!intent.hasExtra(EXTRA_BENCHMARK_WORKLOAD)) return DEFAULT_BENCHMARK_WORKLOAD;
        final String workload;
        try {
            workload = intent.getStringExtra(EXTRA_BENCHMARK_WORKLOAD);
        } catch (final ClassCastException error) {
            throw new IllegalArgumentException("Benchmark workload must be a string.", error);
        }
        if (!isAllowedBenchmarkWorkload(workload)) {
            throw new IllegalArgumentException("Benchmark workload is not allowlisted.");
        }
        return workload;
    }

    static String benchmarkAutomationMotionScenario(final Intent intent) {
        if (intent == null || !ACTION_BENCHMARK.equals(intent.getAction()) ||
                !intent.hasExtra(EXTRA_BENCHMARK_MOTION)) return null;
        if (!BuildConfig.MOTION_VALIDATION) {
            throw new IllegalArgumentException("Motion validation is not enabled in this benchmark package.");
        }
        if (intent.hasExtra(EXTRA_BENCHMARK_WORKLOAD)) {
            throw new IllegalArgumentException("Motion validation cannot be combined with a fixed-pose benchmark workload.");
        }
        final String scenario;
        try {
            scenario = intent.getStringExtra(EXTRA_BENCHMARK_MOTION);
        } catch (final ClassCastException error) {
            throw new IllegalArgumentException("Benchmark motion scenario must be a string.", error);
        }
        if (!isAllowedBenchmarkMotionScenario(scenario)) {
            throw new IllegalArgumentException("Benchmark motion scenario is not allowlisted.");
        }
        return scenario;
    }

    private static boolean isAllowedBenchmarkMotionScenario(final String scenario) {
        return "keeper-retry-reward".equals(scenario) || "keeper-first-entry".equals(scenario) ||
                "torch-low-opening".equals(scenario) || "shaft-up".equals(scenario) ||
                "waterfall-equipment".equals(scenario) || "torch-drench".equals(scenario);
    }

    private static boolean isAllowedBenchmarkWorkload(final String workload) {
        return DEFAULT_BENCHMARK_WORKLOAD.equals(workload) ||
                "lantern-held-high-v1".equals(workload) ||
                "lantern-held-low-v1".equals(workload) ||
                "lantern-grazing-v1".equals(workload) ||
                "lantern-motion-extreme-v1".equals(workload) ||
                "lantern-reveal-sequence-v1".equals(workload);
    }

    private boolean consumeBenchmarkAutomationIntent(final Intent intent, final boolean freshLaunch) {
        if (intent == null || !ACTION_BENCHMARK.equals(intent.getAction())) return false;
        try {
            final String id = benchmarkAutomationRequestId(intent);
            final String motionScenario = benchmarkAutomationMotionScenario(intent);
            final String workload = benchmarkAutomationWorkload(intent);
            // Consume even a duplicate request; recreation must not replay it.
            intent.setAction(Intent.ACTION_MAIN);
            intent.removeExtra(EXTRA_BENCHMARK_RUN_ID);
            intent.removeExtra(EXTRA_BENCHMARK_WORKLOAD);
            intent.removeExtra(EXTRA_BENCHMARK_MOTION);
            if (benchmarkAutomationId != null || benchmarkRunning) {
                Log.w(TAG, "Rejected benchmark automation while another run is active.");
                return true;
            }
            benchmarkAutomationId = id;
            benchmarkAutomationWorkload = workload;
            benchmarkAutomationMotionScenario = motionScenario;
            benchmarkAutomationPending = true;
            benchmarkAutomationStartedAt = SystemClock.elapsedRealtime();
            ProbeBridge.setRequiredRayQueryCompute(false);
            handler.removeCallbacks(runStartupUpdateCheck);
            startupUpdateCheckScheduled = false;
        } catch (final IllegalArgumentException error) {
            Log.e(TAG, "HORDE_BENCHMARK_EXPORT status=rejected " + error.getMessage());
            if (freshLaunch) handler.post(this::finishAndRemoveTask);
        }
        return true;
    }

    private void finishBenchmarkAutomation(final int nativeStatus) {
        if (benchmarkAutomationId == null || benchmarkAutomationFinishing) return;
        benchmarkAutomationFinishing = true;
        benchmarkAutomationPending = false;
        benchmarkRunning = false;
        setBenchmarkStatusExpanded(false);
        if (nativeStatus != 2) ProbeBridge.cancelBenchmark();
        final String runId = benchmarkAutomationId;
        final String workload = benchmarkAutomationWorkload;
        final boolean motionValidation = benchmarkAutomationMotionScenario != null;
        if (motionValidation) ProbeBridge.finishBenchmarkMotionValidation();
        final File privateReports = new File(getFilesDir(), REPORT_DIRECTORY);
        final File externalFiles = getExternalFilesDir(null);
        new Thread(() -> {
            try {
                final BenchmarkAutomationExport.Result result = BenchmarkAutomationExport.export(
                    privateReports, externalFiles, runId, workload, nativeStatus);
                Log.i(TAG, "HORDE_BENCHMARK_EXPORT run_id=" + runId +
                        " status=" + (result.successful ? "complete" : "invalid") +
                        " directory=" + result.directory.getAbsolutePath() +
                        " detail=" + result.detail);
            } catch (final Exception error) {
                Log.e(TAG, "HORDE_BENCHMARK_EXPORT run_id=" + runId + " status=export-failed", error);
            } finally {
                handler.post(() -> {
                    if (!isDestroyed() && !isFinishing()) finishAndRemoveTask();
                });
            }
        }, "horde-benchmark-export").start();
    }

    private void showBenchmarkReport(final boolean completed) {
        closeBenchmarkSummaryReview();
        benchmarkRunning = false;
        setBenchmarkStatusExpanded(false);
        benchmarkReportVisible = true;
        menuVisible = true;
        diagnosticsVisible = false;
        setGameplayPaused(true);
        clearTouchState();
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        diagnosticsPanel.setVisibility(View.GONE);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();

        final LinearLayout panel = createPanel(getString(R.string.benchmark_report),
                completed ? getString(R.string.benchmark_complete) : getString(R.string.benchmark_invalid));
        if (completed && BenchmarkSummaryReview.validUuid(readyBenchmarkSummaryRunId())) {
            addMenuButton(panel, getString(R.string.benchmark_public_preview), () -> showBenchmarkSummaryReview(true));
            addMenuButton(panel, getString(R.string.benchmark_summary_review), this::showBenchmarkSummaryReview);
        }
        final TextView report = new TextView(this);
        report.setText(latestBenchmarkReport);
        report.setTextColor(0xFFD8F0D0);
        report.setTextSize(11);
        report.setTypeface(Typeface.MONOSPACE);
        report.setTextIsSelectable(true);
        report.setPadding(0, 0, 0, dp(14));
        panel.addView(report, matchWrap());
        addMenuButtonRow(panel,
                getString(R.string.copy_report), this::copyBenchmarkReport,
                getString(R.string.save_report), this::saveBenchmarkReport);
        addMenuButton(panel, getString(R.string.back), () -> showMainMenu(false));
        attachPanel(panel);
    }

    private String readyBenchmarkSummaryRunId() {
        try { return ProbeBridge.getReadyBenchmarkSummaryRunId(); }
        catch (RuntimeException | LinkageError unavailable) { return ""; }
    }

    private void showBenchmarkSummaryReview() {
        showBenchmarkSummaryReview(false);
    }

    private void showBenchmarkSummaryReview(boolean publicPreview) {
        final String runId = readyBenchmarkSummaryRunId();
        if (!BenchmarkSummaryReview.validUuid(runId)) {
            Toast.makeText(this, R.string.benchmark_summary_unavailable, Toast.LENGTH_LONG).show();
            return;
        }
        closeBenchmarkSummaryReview();
        benchmarkSummaryReview = new BenchmarkSummaryReview(runId, publicPreview);
        benchmarkSummaryVisible = true;
        renderBenchmarkSummaryForm();
    }

    private void renderBenchmarkSummaryForm() {
        final BenchmarkSummaryReview owner = benchmarkSummaryReview;
        final long generation = benchmarkSummaryFormGeneration;
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel(getString(owner.isPublicPreview()
                        ? R.string.benchmark_public_preview : R.string.benchmark_summary_review),
                getString(R.string.benchmark_summary_local_only));
        addBody(panel, getString(owner.isPublicPreview() ? R.string.benchmark_public_scope : R.string.benchmark_summary_scope));
        benchmarkSummaryDestination=createMenuButton(getString(owner.isPublicPreview()?
                R.string.benchmark_switch_private:R.string.benchmark_switch_public),
                benchmarkSummaryAction(owner,generation,() -> {
                    if(benchmarkSummarySendControls!=null && !benchmarkSummarySendControls.canChangeDestination()) {
                        Toast.makeText(this,R.string.statistics_destination_busy,Toast.LENGTH_LONG).show();return;
                    }
                    showBenchmarkSummaryReview(!owner.isPublicPreview());
                }));
        benchmarkSummaryConsent = new CheckBox(this);
        benchmarkSummaryConsent.setText(owner.isPublicPreview() ? R.string.benchmark_public_consent : R.string.benchmark_summary_consent);
        stylePlaytestConsent(benchmarkSummaryConsent);
        benchmarkSummaryConsent.setMinHeight(dp(48));
        benchmarkSummaryConsent.setVisibility(owner.isPublicPreview()?View.GONE:View.VISIBLE);
        panel.addView(benchmarkSummaryConsent, matchWrap());
        benchmarkSummaryHardware = new CheckBox(this);
        benchmarkSummaryHardware.setText(R.string.benchmark_summary_hardware);
        stylePlaytestConsent(benchmarkSummaryHardware);
        benchmarkSummaryHardware.setMinHeight(dp(48));
        panel.addView(benchmarkSummaryHardware, matchWrap());
        addBody(panel, getString(R.string.benchmark_summary_cooling_help));
        benchmarkSummaryCooling = createPlaytestChoice(getResources().getStringArray(R.array.benchmark_summary_cooling));
        benchmarkSummaryCooling.setContentDescription(getString(R.string.benchmark_summary_cooling_help));
        benchmarkSummaryCooling.setMinimumHeight(dp(48));
        panel.addView(benchmarkSummaryCooling, matchWrap());
        benchmarkSummaryStatus = new TextView(this);
        benchmarkSummaryStatus.setTextColor(HordeUiTokens.PARCHMENT);
        benchmarkSummaryStatus.setTextSize(14);
        panel.addView(benchmarkSummaryStatus, matchWrap());
        benchmarkSummaryPrepare = createMenuButton(getString(R.string.benchmark_summary_prepare),
                benchmarkSummaryAction(owner, generation, this::prepareBenchmarkSummary));
        benchmarkSummaryPrepare.setMinHeight(dp(48));
        benchmarkSummaryPrepare.setEnabled(owner.isPublicPreview());
        panel.addView(benchmarkSummaryPrepare, menuButtonLayoutParams());
        benchmarkSummaryConsent.setOnCheckedChangeListener((button, checked) -> {
            if (isCurrentBenchmarkSummaryForm(owner, generation) && !owner.isPublicPreview())
                benchmarkSummaryPrepare.setEnabled(checked && !owner.isPrepared());
        });
        benchmarkSummaryJson = new TextView(this);
        benchmarkSummaryJson.setTextColor(HordeUiTokens.PARCHMENT);
        benchmarkSummaryJson.setTextSize(14);
        benchmarkSummaryJson.setTypeface(Typeface.MONOSPACE);
        benchmarkSummaryJson.setTextIsSelectable(true);
        benchmarkSummaryTechnical=new LinearLayout(this);
        benchmarkSummaryTechnical.setOrientation(LinearLayout.VERTICAL);
        benchmarkSummaryTechnical.setVisibility(View.GONE);
        benchmarkSummaryCopy = createMenuButton(getString(R.string.benchmark_summary_copy),
                benchmarkSummaryAction(owner, generation, this::copyBenchmarkSummary));
        benchmarkSummarySave = createMenuButton(getString(R.string.benchmark_summary_save),
                benchmarkSummaryAction(owner, generation, this::chooseBenchmarkSummaryDestination));
        benchmarkSummaryEdit = createMenuButton(getString(R.string.benchmark_summary_edit),
                benchmarkSummaryAction(owner, generation, this::editBenchmarkSummary));
        for (Button button : new Button[]{benchmarkSummaryCopy, benchmarkSummarySave, benchmarkSummaryEdit}) {
            button.setMinHeight(dp(48));
            button.setVisibility(View.GONE);
            benchmarkSummaryTechnical.addView(button, menuButtonLayoutParams());
        }
        benchmarkSummaryTechnical.addView(benchmarkSummaryJson, matchWrap());
        benchmarkSummarySendControls = StatisticsReportSendControls.benchmark(this, panel, reportExecutor,
                owner, StatisticsReportSendControls.Services.production(this), benchmarkSummaryTechnical);
        benchmarkSummaryDetails=createMenuButton(getString(R.string.benchmark_technical_details),
                benchmarkSummaryAction(owner,generation,() -> {
                    setBenchmarkTechnicalExpanded(benchmarkSummaryTechnical.getVisibility()!=View.VISIBLE);
                }));
        benchmarkSummaryDetails.setMinHeight(dp(48));benchmarkSummaryDetails.setVisibility(View.GONE);
        if(android.os.Build.VERSION.SDK_INT>=28)benchmarkSummaryDetails.setAccessibilityHeading(true);
        setBenchmarkTechnicalExpanded(false);
        panel.addView(benchmarkSummaryDetails,menuButtonLayoutParams());
        panel.addView(benchmarkSummaryTechnical,matchWrap());
        panel.addView(benchmarkSummaryDestination,menuButtonLayoutParams());
        addMenuButton(panel, getString(R.string.back),
                benchmarkSummaryAction(owner, generation, () -> showBenchmarkReport(true)));
        attachPanel(panel);
    }

    private void setBenchmarkTechnicalExpanded(boolean expanded) {
        benchmarkSummaryTechnical.setVisibility(expanded?View.VISIBLE:View.GONE);
        benchmarkSummaryDetails.setText(expanded?R.string.benchmark_technical_hide:R.string.benchmark_technical_details);
        if(android.os.Build.VERSION.SDK_INT>=30)benchmarkSummaryDetails.setStateDescription(
            getString(expanded?R.string.benchmark_technical_expanded:R.string.benchmark_technical_collapsed));
    }

    private boolean isCurrentBenchmarkSummaryForm(BenchmarkSummaryReview owner, long generation) {
        return benchmarkSummaryVisible && benchmarkSummaryReview == owner &&
                benchmarkSummaryFormGeneration == generation;
    }

    private Runnable benchmarkSummaryAction(BenchmarkSummaryReview owner, long generation, Runnable action) {
        return () -> { if (isCurrentBenchmarkSummaryForm(owner, generation)) action.run(); };
    }

    private void prepareBenchmarkSummary() {
        final BenchmarkSummaryReview owner = benchmarkSummaryReview;
        if (!benchmarkSummaryVisible || owner == null || owner.isPrepared() ||
                (!owner.isPublicPreview() && !benchmarkSummaryConsent.isChecked())) return;
        final SimpleDateFormat utc = new SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.ROOT);
        utc.setTimeZone(TimeZone.getTimeZone("UTC"));
        final BenchmarkSummaryReview.Preparer preparer = owner.isPublicPreview()
                ? ProbeBridge::preparePublicBenchmarkPreview : ProbeBridge::prepareBenchmarkSummaryReport;
        if (!owner.prepare(true, benchmarkSummaryHardware.isChecked(), benchmarkSummaryCooling.getSelectedItemPosition(),
                UUID.randomUUID().toString(), utc.format(new Date()), preparer)) {
            benchmarkSummaryStatus.setText(R.string.benchmark_summary_unavailable);
            return;
        }
        benchmarkSummaryConsent.setEnabled(false);
        benchmarkSummaryHardware.setEnabled(false);
        benchmarkSummaryCooling.setEnabled(false);
        benchmarkSummaryPrepare.setEnabled(false);
        benchmarkSummaryStatus.setText(owner.isPublicPreview()?benchmarkPublicPreparedSummary(owner):getString(R.string.benchmark_summary_prepared));
        benchmarkSummaryJson.setText(owner.json()); // Literal exact native UTF-8 JSON; never reserialized.
        benchmarkSummaryDetails.setVisibility(View.VISIBLE);
        benchmarkSummaryCopy.setVisibility(View.VISIBLE);
        benchmarkSummarySave.setVisibility(View.VISIBLE);
        benchmarkSummaryEdit.setVisibility(View.VISIBLE);
        if (benchmarkSummarySendControls != null) benchmarkSummarySendControls.refresh();
    }

    private String benchmarkPublicPreparedSummary(BenchmarkSummaryReview owner) {
        String summary=getString(R.string.benchmark_public_prepared);
        try {
            // Presentation only: never replace, canonicalise or submit these parsed values.
            final JSONObject result=new JSONObject(owner.json()).getJSONObject("result");
            final int frames=result.getJSONObject("overall").getInt("measuredFrames");
            final int scale=result.getJSONObject("configuration").getInt("renderScalePercent");
            if(frames>0 && scale>=25 && scale<=100)
                summary=getString(R.string.benchmark_public_summary,frames,scale)+"\n"+summary;
        } catch(Exception unavailable) { /* The exact native preview remains available in Technical details. */ }
        return summary+"\n"+getString(benchmarkSummaryHardware.isChecked()?
                R.string.benchmark_hardware_included:R.string.benchmark_hardware_omitted);
    }

    private void copyBenchmarkSummary() {
        if (!benchmarkSummaryVisible || benchmarkSummaryReview == null || !benchmarkSummaryReview.isPrepared()) return;
        final ClipboardManager clipboard = (ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
        if (clipboard == null) { benchmarkSummaryStatus.setText(R.string.report_copy_failed); return; }
        clipboard.setPrimaryClip(ClipData.newPlainText(getString(R.string.benchmark_summary_review), benchmarkSummaryReview.json()));
        benchmarkSummaryStatus.setText(R.string.report_copied);
    }

    private void editBenchmarkSummary() {
        if (!benchmarkSummaryVisible || benchmarkSummaryReview == null) return;
        if(benchmarkSummarySendControls!=null && !benchmarkSummarySendControls.canChangeDestination()) {
            Toast.makeText(this,R.string.statistics_edit_busy,Toast.LENGTH_LONG).show();return;
        }
        final PlaytestReportExport export = benchmarkSummaryReview.exportOwner();
        if (export != null && (export.state() == PlaytestReportExport.State.CHOOSING ||
                export.state() == PlaytestReportExport.State.WRITING)) return;
        final String runId = benchmarkSummaryReview.runId();
        final boolean publicPreview = benchmarkSummaryReview.isPublicPreview();
        closeBenchmarkSummaryReview();
        benchmarkSummaryReview = new BenchmarkSummaryReview(runId, publicPreview);
        benchmarkSummaryVisible = true;
        renderBenchmarkSummaryForm(); // New preparation needs new UUID and fresh unchecked consent.
    }

    private void chooseBenchmarkSummaryDestination() {
        if (!benchmarkSummaryVisible || benchmarkSummaryReview == null) return;
        // One platform picker may outlive Back. Its result must drain before another launch.
        if (benchmarkSummaryPickerReview != null) {
            benchmarkSummaryStatus.setText(R.string.benchmark_summary_picker_pending);
            return;
        }
        if (!benchmarkSummaryReview.beginSave()) return;
        final PlaytestReportExport owner = benchmarkSummaryReview.exportOwner();
        benchmarkSummaryPickerToken = owner.token();
        benchmarkSummaryPickerGeneration = benchmarkSummaryFormGeneration;
        benchmarkSummaryPickerReview = benchmarkSummaryReview;
        benchmarkSummarySave.setEnabled(false);
        benchmarkSummaryEdit.setEnabled(false);
        benchmarkSummaryStatus.setText(R.string.playtest_choose_destination);
        final Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("application/json");
        intent.putExtra(Intent.EXTRA_TITLE, benchmarkSummaryReview.isPublicPreview()
                ? "HordeLanternRT-public-preview.json" : "HordeLanternRT-benchmark-statistics.json");
        try { startActivityForResult(intent, REQUEST_SAVE_BENCHMARK_SUMMARY); }
        catch (RuntimeException unavailable) {
            benchmarkSummaryPickerReview = null;
            owner.pickerCancelled(benchmarkSummaryPickerToken);
            benchmarkSummarySaveFailed(R.string.playtest_picker_failed);
        }
    }

    private void benchmarkSummarySaveFailed(int message) {
        benchmarkSummaryStatus.setText(message);
        benchmarkSummarySave.setText(R.string.playtest_retry);
        benchmarkSummarySave.setEnabled(true);
        benchmarkSummaryEdit.setEnabled(true);
    }

    private void finishBenchmarkSummaryPicker(int resultCode, Intent data) {
        final BenchmarkSummaryReview review = benchmarkSummaryPickerReview;
        final long generation = benchmarkSummaryPickerGeneration;
        benchmarkSummaryPickerReview = null;
        if (!benchmarkSummaryVisible || review == null || review != benchmarkSummaryReview ||
                generation != benchmarkSummaryFormGeneration || review.exportOwner() == null) return;
        final PlaytestReportExport owner = review.exportOwner();
        final long attempt = benchmarkSummaryPickerToken;
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            if (owner.pickerCancelled(attempt)) benchmarkSummarySaveFailed(R.string.playtest_cancelled);
            return;
        }
        final byte[] bytes = owner.startWrite(attempt);
        if (bytes == null) return;
        benchmarkSummaryStatus.setText(R.string.playtest_saving);
        final android.content.ContentResolver resolver = getApplicationContext().getContentResolver();
        final Uri destination = data.getData();
        try {
            reportExecutor.execute(() -> {
                final boolean saved = PlaytestReportExport.writeApproved(owner, attempt, bytes,
                        () -> resolver.openOutputStream(destination, "wt"));
                handler.post(() -> {
                    if (!benchmarkSummaryVisible || benchmarkSummaryReview != review ||
                            generation != benchmarkSummaryFormGeneration || !owner.complete(attempt, saved)) return;
                    if (saved) {
                        benchmarkSummaryStatus.setText(R.string.playtest_saved);
                        benchmarkSummarySave.setEnabled(false);
                        benchmarkSummaryEdit.setEnabled(true);
                    } else benchmarkSummarySaveFailed(R.string.playtest_save_failed);
                });
            });
        } catch (RejectedExecutionException saturated) {
            owner.complete(attempt, false);
            benchmarkSummarySaveFailed(R.string.playtest_save_failed);
        }
    }

    private void closeBenchmarkSummaryReview() {
        ++benchmarkSummaryFormGeneration;
        if (benchmarkSummarySendControls != null) benchmarkSummarySendControls.close();
        benchmarkSummarySendControls = null;
        if (benchmarkSummaryReview != null) benchmarkSummaryReview.close();
        benchmarkSummaryReview = null;
        benchmarkSummaryVisible = false;
        benchmarkSummaryConsent = null;
        benchmarkSummaryDestination = null;
        benchmarkSummaryHardware = null;
        benchmarkSummaryCooling = null;
        benchmarkSummaryStatus = null;
        benchmarkSummaryJson = null;
        benchmarkSummaryTechnical = null;
        benchmarkSummaryDetails = null;
        benchmarkSummaryPrepare = null;
        benchmarkSummaryCopy = null;
        benchmarkSummarySave = null;
        benchmarkSummaryEdit = null;
    }

    private void copyBenchmarkReport() {
        final ClipboardManager clipboard = (ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
        if (clipboard == null) {
            Toast.makeText(this, R.string.report_copy_failed, Toast.LENGTH_LONG).show();
            return;
        }
        clipboard.setPrimaryClip(ClipData.newPlainText(getString(R.string.benchmark_report), latestBenchmarkReport));
        Toast.makeText(this, R.string.report_copied, Toast.LENGTH_SHORT).show();
    }

    private void saveBenchmarkReport() {
        final Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("text/plain");
        intent.putExtra(Intent.EXTRA_TITLE, "HordeLanternRT-benchmark.txt");
        try {
            startActivityForResult(intent, REQUEST_SAVE_BENCHMARK);
        } catch (final RuntimeException error) {
            Log.e(TAG, "Failed to open benchmark document picker.", error);
            Toast.makeText(this, R.string.report_save_failed, Toast.LENGTH_LONG).show();
        }
    }

    private void showPlaytestReport() {
        // Entry is only from the existing paused menu; no gameplay/sound authority changes.
        playtestReportVisible = true;
        ++playtestFormGeneration;
        playtestExport = new PlaytestReportExport();
        playtestSubmission = newPlaytestSubmission();
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel(getString(R.string.playtest_report),
                getString(R.string.playtest_local_only));
        addBody(panel, getString(R.string.playtest_privacy));
        addBody(panel, getString(R.string.playtest_category));
        playtestCategory = createPlaytestChoice(getResources().getStringArray(R.array.playtest_categories));
        panel.addView(playtestCategory);
        addBody(panel, getString(R.string.playtest_impact));
        playtestImpact = createPlaytestChoice(getResources().getStringArray(R.array.playtest_impacts));
        playtestImpact.setSelection(2);
        panel.addView(playtestImpact);
        addBody(panel, getString(R.string.playtest_note_help));
        playtestNote = new EditText(this);
        playtestNote.setHint(R.string.playtest_note_hint);
        playtestNote.setTextColor(Color.WHITE);
        playtestNote.setHintTextColor(0xFFADADAD);
        playtestNote.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE |
                InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
        playtestNote.setMinLines(3);
        playtestNote.setMaxLines(8);
        panel.addView(playtestNote);
        addBody(panel, getString(R.string.playtest_remote_section));
        playtestRemoteConsent = new CheckBox(this);
        playtestRemoteConsent.setText(R.string.playtest_remote_consent);
        stylePlaytestConsent(playtestRemoteConsent);
        panel.addView(playtestRemoteConsent);
        playtestRemoteContext = new CheckBox(this);
        playtestRemoteContext.setText(R.string.playtest_remote_context_consent);
        stylePlaytestConsent(playtestRemoteContext);
        panel.addView(playtestRemoteContext);
        playtestRemoteScreenshot = new CheckBox(this);
        playtestRemoteScreenshot.setText(R.string.playtest_remote_screenshot_consent);
        stylePlaytestConsent(playtestRemoteScreenshot);
        panel.addView(playtestRemoteScreenshot);
        playtestPreview = new ImageView(this);
        playtestPreview.setAdjustViewBounds(true);
        playtestPreview.setScaleType(ImageView.ScaleType.FIT_CENTER);
        playtestPreview.setContentDescription(getString(R.string.playtest_preview_description));
        playtestPreview.setVisibility(View.GONE);
        panel.addView(playtestPreview, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dp(220)));
        playtestStatus = new TextView(this);
        playtestStatus.setTextColor(0xFFFFDEAD);
        playtestStatus.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        panel.addView(playtestStatus);
        playtestRemotePrepare = createMenuButton(getString(R.string.playtest_prepare_remote),
                this::preparePlaytestSubmission);
        panel.addView(playtestRemotePrepare, menuButtonLayoutParams());
        playtestRemoteSend = createMenuButton(getString(R.string.playtest_verify_send),
                this::verifyAndSendPlaytestReport);
        playtestRemoteSend.setVisibility(View.GONE);
        panel.addView(playtestRemoteSend, menuButtonLayoutParams());
        playtestEdit = createMenuButton(getString(R.string.playtest_edit), this::requestPlaytestEdit);
        playtestEdit.setVisibility(View.GONE);
        panel.addView(playtestEdit, menuButtonLayoutParams());
        addBody(panel, getString(R.string.playtest_local_section));
        playtestContext = new CheckBox(this);
        playtestContext.setText(R.string.playtest_context_consent);
        stylePlaytestConsent(playtestContext);
        panel.addView(playtestContext);
        playtestConsent = new CheckBox(this);
        playtestConsent.setText(R.string.playtest_export_consent);
        stylePlaytestConsent(playtestConsent);
        panel.addView(playtestConsent);
        playtestSave = createMenuButton(getString(R.string.playtest_save_json), this::preparePlaytestExport);
        panel.addView(playtestSave, menuButtonLayoutParams());
        addMenuButton(panel, getString(R.string.back), this::requestClosePlaytestReport);
        attachPanel(panel);
    }

    private void setPlaytestFieldsEnabled(final boolean enabled) {
        playtestNote.setEnabled(enabled);
        playtestCategory.setEnabled(enabled);
        playtestImpact.setEnabled(enabled);
        playtestConsent.setEnabled(enabled);
        playtestContext.setEnabled(enabled);
        playtestRemoteConsent.setEnabled(enabled);
        playtestRemoteContext.setEnabled(enabled);
        playtestRemoteScreenshot.setEnabled(enabled);
    }

    private void stylePlaytestConsent(final CheckBox box) {
        box.setTextColor(Color.WHITE);
        box.setButtonTintList(android.content.res.ColorStateList.valueOf(0xFFFFDEAD));
        box.setChecked(false);
    }

    /** Guard is independent of View.enabled so stale or accessibility-triggered clicks cannot abandon a send. */
    void requestPlaytestEdit() {
        final PlaytestReportSubmission.State state = playtestSubmission == null
                ? PlaytestReportSubmission.State.DRAFT : playtestSubmission.state();
        if (state == PlaytestReportSubmission.State.IN_FLIGHT) return;
        if (state == PlaytestReportSubmission.State.RETRYABLE) {
            showPlaytestDecision(R.string.playtest_edit_uncertain, state, this::beginPlaytestEdit);
        } else if (state == PlaytestReportSubmission.State.QUEUED ||
                state == PlaytestReportSubmission.State.SENT) {
            showPlaytestDecision(R.string.playtest_edit_accepted, state, this::beginPlaytestEdit);
        } else beginPlaytestEdit();
    }

    /** A decision only applies to the exact visible form and submission state that opened it. */
    private void showPlaytestDecision(final int messageResource,
                                     final PlaytestReportSubmission.State requiredState,
                                     final Runnable confirmed) {
        dismissPlaytestDecisionDialog();
        final long generation = playtestFormGeneration;
        final PlaytestReportSubmission owner = playtestSubmission;
        final AlertDialog dialog = new AlertDialog.Builder(this)
                .setTitle(R.string.playtest_report)
                .setMessage(messageResource)
                .setNegativeButton(R.string.playtest_stay_here, null)
                .setPositiveButton(R.string.playtest_edit_continue, null)
                .create();
        playtestDecisionDialog = dialog;
        dialog.setOnDismissListener(ignored -> {
            if (playtestDecisionDialog == dialog) playtestDecisionDialog = null;
        });
        dialog.setOnShowListener(ignored -> dialog.getButton(AlertDialog.BUTTON_POSITIVE)
                .setOnClickListener(view -> {
                    final boolean stillCurrent = playtestDecisionDialog == dialog &&
                            playtestReportVisible && playtestFormGeneration == generation &&
                            playtestSubmission == owner && owner != null && owner.state() == requiredState;
                    dialog.dismiss();
                    if (stillCurrent) confirmed.run();
                }));
        dialog.show();
        installControllerDialog(dialog);
    }

    private void dismissPlaytestDecisionDialog() {
        final AlertDialog dialog = playtestDecisionDialog;
        playtestDecisionDialog = null;
        if (dialog != null && dialog.isShowing()) dialog.dismiss();
    }

    private void beginPlaytestEdit() {
        invalidateRemotePlaytest(true);
        playtestSubmission = newPlaytestSubmission();
        playtestExport.cancel();
        playtestExport = new PlaytestReportExport();
        setPlaytestFieldsEnabled(true);
        playtestConsent.setChecked(false);
        playtestRemoteConsent.setChecked(false);
        playtestRemoteContext.setChecked(false);
        playtestRemoteScreenshot.setChecked(false);
        playtestSave.setEnabled(true);
        playtestSave.setText(R.string.playtest_save_json);
        playtestRemotePrepare.setEnabled(true);
        playtestRemotePrepare.setVisibility(View.VISIBLE);
        playtestRemoteSend.setVisibility(View.GONE);
        playtestRemoteSend.setText(R.string.playtest_verify_send);
        playtestRemoteSend.setEnabled(true);
        playtestEdit.setEnabled(true);
        playtestEdit.setVisibility(View.GONE);
        playtestStatus.setText("");
    }

    private void requestClosePlaytestReport() {
        final PlaytestReportSubmission.State state = playtestSubmission == null
                ? PlaytestReportSubmission.State.DRAFT : playtestSubmission.state();
        if (state == PlaytestReportSubmission.State.IN_FLIGHT) {
            showPlaytestDecision(R.string.playtest_close_inflight, state, this::closePlaytestReport);
        } else if (state == PlaytestReportSubmission.State.RETRYABLE) {
            showPlaytestDecision(R.string.playtest_close_uncertain, state, this::closePlaytestReport);
        } else closePlaytestReport();
    }

    private PlaytestReportSubmission newPlaytestSubmission() {
        return new PlaytestReportSubmission(reportExecutor::execute,
                new PlaytestReportSubmission.HttpsTransport());
    }

    private static final class CaptureOutcome {
        final boolean pending;
        final byte[] png;
        CaptureOutcome(boolean pending, byte[] png) { this.pending = pending; this.png = png; }
    }

    private void preparePlaytestSubmission() {
        if (!playtestRemoteConsent.isChecked()) {
            playtestStatus.setText(R.string.playtest_consent_remote_required);
            return;
        }
        final long generation = ++playtestFormGeneration;
        final String id = UUID.randomUUID().toString();
        final SimpleDateFormat utc = new SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.ROOT);
        utc.setTimeZone(TimeZone.getTimeZone("UTC"));
        final String capturedAt = utc.format(new Date());
        final boolean includeContext = playtestRemoteContext.isChecked();
        final boolean includeScreenshot = playtestRemoteScreenshot.isChecked();
        playtestRemoteReportId = id;
        playtestRemoteCapturedAt = capturedAt;

        // Native validation happens before requesting an RT-frame capture. This
        // validation envelope is discarded; only the final native bytes are frozen.
        final byte[] validation;
        try {
            validation = ProbeBridge.preparePlaytestSubmission(id, capturedAt,
                    playtestCategory.getSelectedItemPosition(), playtestImpact.getSelectedItemPosition(),
                    playtestNote.getText().toString(), true, includeContext, Build.MODEL,
                    false, 0L, null);
        } catch (RuntimeException | LinkageError unavailable) {
            playtestStatus.setText(R.string.playtest_prepare_failed);
            return;
        }
        if (!isPreparedEnvelope(validation)) {
            wipe(validation);
            playtestStatus.setText(R.string.playtest_prepare_failed);
            return;
        }
        wipe(validation);
        setPlaytestFieldsEnabled(false);
        playtestSave.setEnabled(false);
        playtestRemotePrepare.setEnabled(false);
        playtestEdit.setVisibility(View.GONE);
        playtestRemoteSend.setVisibility(View.GONE);
        if (!includeScreenshot) {
            final byte[] prepared = prepareFinalRemoteEnvelope(id, capturedAt, includeContext, false, 0L, null);
            finishRemotePreparation(generation, prepared, null);
            return;
        }

        final long token;
        try { token = ProbeBridge.requestPlaytestCapture(true); }
        catch (RuntimeException | LinkageError unavailable) {
            remoteCaptureFailed(generation);
            return;
        }
        if (token <= 0L) {
            remoteCaptureFailed(generation);
            return;
        }
        playtestCaptureToken = token;
        playtestCaptureStartedAt = SystemClock.elapsedRealtime();
        playtestStatus.setText(R.string.playtest_capture_wait);
        pollPlaytestCapture(generation, token);
    }

    private static boolean isPreparedEnvelope(final byte[] value) {
        return value != null && value.length > 1 && value[0] == 0;
    }

    private byte[] prepareFinalRemoteEnvelope(final String id, final String capturedAt,
            final boolean includeContext, final boolean includeScreenshot,
            final long captureToken, final byte[] png) {
        try {
            return ProbeBridge.preparePlaytestSubmission(id, capturedAt,
                    playtestCategory.getSelectedItemPosition(), playtestImpact.getSelectedItemPosition(),
                    playtestNote.getText().toString(), true, includeContext, Build.MODEL,
                    includeScreenshot, captureToken, png);
        } catch (RuntimeException | LinkageError unavailable) { return null; }
    }

    private void pollPlaytestCapture(final long generation, final long token) {
        if (!playtestReportVisible || generation != playtestFormGeneration || token != playtestCaptureToken) return;
        if (SystemClock.elapsedRealtime() - playtestCaptureStartedAt >= 10_000L) {
            remoteCaptureFailed(generation);
            return;
        }
        try {
            reportExecutor.execute(() -> {
                final CaptureOutcome outcome = takeAndEncodePlaytestCapture(token);
                handler.post(() -> {
                    if (!playtestReportVisible || generation != playtestFormGeneration ||
                            token != playtestCaptureToken) {
                        wipe(outcome.png);
                        return;
                    }
                    if (SystemClock.elapsedRealtime() - playtestCaptureStartedAt >= 10_000L) {
                        wipe(outcome.png);
                        remoteCaptureFailed(generation);
                        return;
                    }
                    if (outcome.pending) {
                        handler.postDelayed(() -> pollPlaytestCapture(generation, token), 100L);
                        return;
                    }
                    if (outcome.png == null) {
                        remoteCaptureFailed(generation);
                        return;
                    }
                    playtestPreparedPng = outcome.png;
                    final byte[] prepared = prepareFinalRemoteEnvelope(playtestRemoteReportId,
                            playtestRemoteCapturedAt, playtestRemoteContext.isChecked(), true,
                            token, playtestPreparedPng);
                    finishRemotePreparation(generation, prepared, playtestPreparedPng);
                });
            });
        } catch (RejectedExecutionException saturated) { remoteCaptureFailed(generation); }
    }

    private CaptureOutcome takeAndEncodePlaytestCapture(final long token) {
        final int maxOwnedCaptureBytes = 32 * 1024 * 1024 + 9;
        byte[] raw = null;
        try {
            raw = ProbeBridge.takePlaytestCapture(token);
            if (raw == null || raw.length == 0 || raw.length > maxOwnedCaptureBytes)
                return new CaptureOutcome(false, null);
            if (raw[0] == 1) return new CaptureOutcome(true, null);
            if (raw[0] != 0 || raw.length < 9) return new CaptureOutcome(false, null);
            final ByteBuffer header = ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN);
            final long widthLong = Integer.toUnsignedLong(header.getInt(1));
            final long heightLong = Integer.toUnsignedLong(header.getInt(5));
            if (widthLong < 1 || heightLong < 1 || widthLong > PlaytestReportScreenshot.MAX_LONG_EDGE ||
                    heightLong > PlaytestReportScreenshot.MAX_LONG_EDGE ||
                    Math.min(widthLong, heightLong) > PlaytestReportScreenshot.MAX_SHORT_EDGE ||
                    9L + widthLong * heightLong * 4L != raw.length) return new CaptureOutcome(false, null);
            byte[] rgba = Arrays.copyOfRange(raw, 9, raw.length);
            try {
                PlaytestReportScreenshot.Result result = PlaytestReportScreenshot.encodeRgba8(
                        rgba, (int) widthLong, (int) heightLong);
                return new CaptureOutcome(false, result.isEncoded() ? result.png : null);
            } finally { wipe(rgba); }
        } catch (RuntimeException | LinkageError unavailable) {
            return new CaptureOutcome(false, null);
        } finally { wipe(raw); }
    }

    private void finishRemotePreparation(final long generation, final byte[] prepared, final byte[] png) {
        if (!playtestReportVisible || generation != playtestFormGeneration) {
            wipe(prepared);
            wipe(png);
            return;
        }
        if (!isPreparedEnvelope(prepared) || playtestSubmission == null ||
                !playtestSubmission.begin(prepared, true)) {
            cancelPlaytestCapture();
            playtestSubmission = newPlaytestSubmission();
            wipe(prepared);
            wipe(png);
            clearPlaytestPng();
            setPlaytestFieldsEnabled(true);
            playtestSave.setEnabled(true);
            playtestRemotePrepare.setEnabled(true);
            playtestEdit.setVisibility(View.VISIBLE);
            playtestStatus.setText(R.string.playtest_prepare_failed);
            return;
        }
        playtestCaptureToken = 0L; // Native accepted and consumed any one-use screenshot ticket.
        wipe(prepared);
        if (png != null && !showPreparedPlaytestPreview(png)) {
            if (playtestCaptureToken > 0L) cancelPlaytestCapture();
            playtestSubmission.cancel();
            playtestSubmission = newPlaytestSubmission();
            clearPlaytestPng();
            setPlaytestFieldsEnabled(true);
            playtestSave.setEnabled(true);
            playtestRemotePrepare.setEnabled(true);
            playtestEdit.setVisibility(View.VISIBLE);
            playtestStatus.setText(R.string.playtest_capture_failed);
            return;
        }
        clearPlaytestPng();
        playtestRemotePrepare.setVisibility(View.GONE);
        playtestRemoteSend.setVisibility(View.VISIBLE);
        playtestRemoteSend.setEnabled(true);
        playtestEdit.setVisibility(View.VISIBLE);
        playtestStatus.setText(R.string.playtest_review_ready);
    }

    private boolean showPreparedPlaytestPreview(final byte[] png) {
        Bitmap decoded = BitmapFactory.decodeByteArray(png, 0, png.length);
        if (decoded == null || decoded.getWidth() > PlaytestReportScreenshot.MAX_LONG_EDGE ||
                decoded.getHeight() > PlaytestReportScreenshot.MAX_LONG_EDGE ||
                Math.min(decoded.getWidth(), decoded.getHeight()) > PlaytestReportScreenshot.MAX_SHORT_EDGE) {
            if (decoded != null) decoded.recycle();
            return false;
        }
        releasePlaytestPreview();
        playtestPreviewBitmap = decoded;
        playtestPreview.setImageBitmap(decoded);
        playtestPreview.setVisibility(View.VISIBLE);
        return true;
    }

    private void remoteCaptureFailed(final long generation) {
        if (generation != playtestFormGeneration || !playtestReportVisible) return;
        cancelPlaytestCapture();
        clearPlaytestPng();
        setPlaytestFieldsEnabled(true);
        playtestSave.setEnabled(true);
        playtestRemotePrepare.setEnabled(true);
        playtestEdit.setVisibility(View.VISIBLE);
        playtestStatus.setText(R.string.playtest_capture_failed);
    }

    private void verifyAndSendPlaytestReport() {
        if (!playtestReportVisible || playtestSubmission == null) return;
        if (playtestSubmission.state() == PlaytestReportSubmission.State.RETRYABLE) {
            if (playtestSubmission.retry() < 0L) return;
        }
        if (playtestSubmission.state() != PlaytestReportSubmission.State.READY) return;
        final long attempt = playtestSubmission.attempt();
        final long formGeneration = playtestFormGeneration;
        playtestRemoteSend.setEnabled(false);
        playtestStatus.setText(R.string.playtest_verification_open);
        try {
            playtestVerification = PlaytestReportVerification.show(this, attempt,
                    candidate -> playtestReportVisible && playtestSubmission != null &&
                            playtestFormGeneration == formGeneration &&
                            playtestSubmission.attempt() == candidate &&
                            playtestSubmission.state() == PlaytestReportSubmission.State.READY,
                    new PlaytestReportVerification.Callback() {
                        @Override public void onVerified(long ownerGeneration, String token) {
                            if (!isCurrentRemoteAttempt(formGeneration, ownerGeneration)) return;
                            playtestVerification = null;
                            playtestEdit.setEnabled(false);
                            playtestStatus.setText(R.string.playtest_sending);
                            final boolean accepted = playtestSubmission.submit(ownerGeneration, token,
                                    (completedAttempt, result) -> handler.post(() ->
                                            showSubmissionResult(formGeneration, completedAttempt, result)));
                            if (!accepted) {
                                playtestEdit.setEnabled(true);
                                playtestRemoteSend.setEnabled(true);
                                playtestStatus.setText(R.string.playtest_verification_failed);
                            }
                        }
                        @Override public void onFailure(long ownerGeneration,
                                PlaytestReportVerification.Failure failure) {
                            if (!isCurrentRemoteAttempt(formGeneration, ownerGeneration)) return;
                            playtestVerification = null;
                            playtestEdit.setEnabled(true);
                            playtestRemoteSend.setEnabled(true);
                            playtestStatus.setText(R.string.playtest_verification_failed);
                        }
                        @Override public void onCancelled(long ownerGeneration) {
                            if (!isCurrentRemoteAttempt(formGeneration, ownerGeneration)) return;
                            playtestVerification = null;
                            playtestEdit.setEnabled(true);
                            playtestRemoteSend.setEnabled(true);
                            playtestStatus.setText(R.string.playtest_verification_cancelled);
                        }
                    });
        } catch (RuntimeException unavailable) {
            playtestRemoteSend.setEnabled(true);
            playtestStatus.setText(R.string.playtest_verification_failed);
        }
    }

    private boolean isCurrentRemoteAttempt(final long formGeneration, final long attempt) {
        return playtestReportVisible && playtestSubmission != null &&
                playtestFormGeneration == formGeneration && playtestSubmission.attempt() == attempt;
    }

    private void showSubmissionResult(final long formGeneration, final long attempt,
            final PlaytestReportSubmission.Result result) {
        if (result == null || !isCurrentRemoteAttempt(formGeneration, attempt)) return;
        playtestRemoteSend.setEnabled(false);
        playtestEdit.setEnabled(true);
        switch (result.code) {
            case QUEUED:
                showSubmissionState(PlaytestReportSubmission.State.QUEUED);
                break;
            case SENT:
                showSubmissionState(PlaytestReportSubmission.State.SENT);
                break;
            case CONTENT_CONFLICT:
                showSubmissionState(PlaytestReportSubmission.State.CONFLICT);
                break;
            case REJECTED:
                showSubmissionState(PlaytestReportSubmission.State.REJECTED);
                break;
            case UNCERTAIN:
                playtestStatus.setText(R.string.playtest_uncertain);
                playtestRemoteSend.setText(R.string.playtest_retry_submission);
                playtestRemoteSend.setVisibility(View.VISIBLE);
                playtestRemoteSend.setEnabled(true);
                break;
            case VERIFICATION_EXPIRED:
                playtestStatus.setText(R.string.playtest_verification_expired);
                playtestRemoteSend.setEnabled(true);
                break;
            case RATE_LIMITED:
                playtestStatus.setText(R.string.playtest_rate_limited);
                playtestRemoteSend.setEnabled(true);
                break;
            default:
                playtestStatus.setText(R.string.playtest_uncertain);
                playtestRemoteSend.setText(R.string.playtest_retry_submission);
                playtestRemoteSend.setVisibility(View.VISIBLE);
                playtestRemoteSend.setEnabled(true);
                break;
        }
    }

    private void showSubmissionState(final PlaytestReportSubmission.State state) {
        playtestRemoteSend.setEnabled(false);
        playtestRemoteSend.setVisibility(View.GONE);
        playtestEdit.setEnabled(true);
        if (state == PlaytestReportSubmission.State.QUEUED) playtestStatus.setText(R.string.playtest_queued);
        else if (state == PlaytestReportSubmission.State.SENT) playtestStatus.setText(R.string.playtest_sent);
        else if (state == PlaytestReportSubmission.State.CONFLICT) playtestStatus.setText(R.string.playtest_conflict);
        else if (state == PlaytestReportSubmission.State.REJECTED) playtestStatus.setText(R.string.playtest_remote_rejected);
    }

    private void cancelPlaytestCapture() {
        final long token = playtestCaptureToken;
        playtestCaptureToken = 0L;
        if (token > 0L) {
            try { ProbeBridge.cancelPlaytestCapture(token); }
            catch (RuntimeException | LinkageError ignored) { /* Capture teardown is best effort. */ }
        }
    }

    private void clearPlaytestPng() {
        wipe(playtestPreparedPng);
        playtestPreparedPng = null;
    }

    private void releasePlaytestPreview() {
        if (playtestPreview != null) playtestPreview.setImageDrawable(null);
        if (playtestPreviewBitmap != null && !playtestPreviewBitmap.isRecycled()) playtestPreviewBitmap.recycle();
        playtestPreviewBitmap = null;
        if (playtestPreview != null) playtestPreview.setVisibility(View.GONE);
    }

    private static void wipe(final byte[] bytes) {
        if (bytes != null) Arrays.fill(bytes, (byte) 0);
    }

    private void invalidateRemotePlaytest(final boolean closing) {
        ++playtestFormGeneration;
        dismissPlaytestDecisionDialog();
        if (playtestVerification != null) {
            playtestVerification.cancel();
            playtestVerification = null;
        }
        cancelPlaytestCapture();
        clearPlaytestPng();
        if (playtestSubmission != null) playtestSubmission.cancel();
        if (closing) releasePlaytestPreview();
    }

    /** UI-owned pause reconciliation seam; kept package-visible for no-JNI Robolectric coverage. */
    void reconcilePlaytestReportForPause() {
        if (!playtestReportVisible || playtestSubmission == null) return;
        final boolean sendWasInFlight = playtestSubmission.state() == PlaytestReportSubmission.State.IN_FLIGHT;
        final boolean interrupted = sendWasInFlight && playtestSubmission.interruptInFlight();
        final PlaytestReportSubmission.State state = playtestSubmission.state();
        final boolean capturePending = playtestCaptureToken > 0L;
        ++playtestFormGeneration;
        dismissPlaytestDecisionDialog();
        if (playtestVerification != null) {
            playtestVerification.cancel();
            playtestVerification = null;
        }
        cancelPlaytestCapture();
        if (capturePending) {
            playtestSubmission = newPlaytestSubmission();
            clearPlaytestPng();
            releasePlaytestPreview();
            setPlaytestFieldsEnabled(true);
            playtestSave.setEnabled(true);
            playtestRemotePrepare.setEnabled(true);
            playtestRemotePrepare.setVisibility(View.VISIBLE);
            playtestRemoteSend.setVisibility(View.GONE);
            playtestRemoteSend.setText(R.string.playtest_verify_send);
            playtestEdit.setEnabled(true);
            playtestEdit.setVisibility(View.VISIBLE);
            playtestRemoteConsent.setChecked(false);
            playtestRemoteContext.setChecked(false);
            playtestRemoteScreenshot.setChecked(false);
            playtestStatus.setText(R.string.playtest_lifecycle_cancelled);
        } else if (state == PlaytestReportSubmission.State.IN_FLIGHT) {
            // Do not offer a second send while an attempt still owns the controller.
            playtestRemoteSend.setEnabled(false);
            playtestEdit.setEnabled(false);
            playtestStatus.setText(R.string.playtest_sending);
        } else if (state == PlaytestReportSubmission.State.RETRYABLE || interrupted) {
            playtestRemoteSend.setText(R.string.playtest_retry_submission);
            playtestRemoteSend.setEnabled(true);
            playtestRemoteSend.setVisibility(View.VISIBLE);
            playtestEdit.setEnabled(true);
            playtestStatus.setText(interrupted || sendWasInFlight ? R.string.playtest_lifecycle_uncertain :
                    R.string.playtest_retry_ready);
        } else if (state == PlaytestReportSubmission.State.READY) {
            playtestRemoteSend.setText(R.string.playtest_verify_send);
            playtestRemoteSend.setEnabled(true);
            playtestRemoteSend.setVisibility(View.VISIBLE);
            playtestEdit.setEnabled(true);
            playtestStatus.setText(R.string.playtest_verification_cancelled);
        } else if (state == PlaytestReportSubmission.State.QUEUED) {
            showSubmissionState(PlaytestReportSubmission.State.QUEUED);
        } else if (state == PlaytestReportSubmission.State.SENT) {
            showSubmissionState(PlaytestReportSubmission.State.SENT);
        } else if (state == PlaytestReportSubmission.State.CONFLICT) {
            showSubmissionState(PlaytestReportSubmission.State.CONFLICT);
        } else if (state == PlaytestReportSubmission.State.REJECTED) {
            showSubmissionState(PlaytestReportSubmission.State.REJECTED);
        }
    }

    private Spinner createPlaytestChoice(final String[] choices) {
        final Spinner spinner = new Spinner(this);
        final ArrayAdapter<String> adapter = new ArrayAdapter<String>(this,
                android.R.layout.simple_spinner_item, choices) {
            @Override public View getView(final int position, final View convertView, final ViewGroup parent) {
                final TextView selected = (TextView) super.getView(position, convertView, parent);
                selected.setTextColor(Color.WHITE); // Selected native item must contrast with the game panel.
                selected.setTextSize(15);
                return selected;
            }
        };
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinner.setAdapter(adapter);
        return spinner;
    }

    private void preparePlaytestExport() {
        if (playtestExport.state() == PlaytestReportExport.State.RETRYABLE) {
            if (playtestExport.retry()) choosePlaytestDestination();
            return;
        }
        if (!playtestConsent.isChecked()) {
            playtestStatus.setText(R.string.playtest_consent_required);
            return;
        }
        final SimpleDateFormat utc = new SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.ROOT);
        utc.setTimeZone(TimeZone.getTimeZone("UTC"));
        final byte[] prepared;
        try {
            prepared = ProbeBridge.preparePlaytestReport(UUID.randomUUID().toString(), utc.format(new Date()),
                    playtestCategory.getSelectedItemPosition(), playtestImpact.getSelectedItemPosition(),
                    playtestNote.getText().toString(), true, playtestContext.isChecked(), Build.MODEL);
        } catch (final RuntimeException | LinkageError unavailable) {
            playtestStatus.setText(R.string.playtest_prepare_failed);
            return;
        }
        if (!playtestExport.begin(prepared, true)) {
            playtestStatus.setText(PlaytestReportExport.preparationError(prepared));
            return;
        }
        setPlaytestFieldsEnabled(false); // Retry owns these exact approved bytes, not later edits.
        playtestRemotePrepare.setEnabled(false);
        choosePlaytestDestination();
    }

    private void choosePlaytestDestination() {
        playtestPickerToken = playtestExport.token();
        playtestSave.setEnabled(false);
        playtestEdit.setVisibility(View.GONE);
        playtestStatus.setText(R.string.playtest_choose_destination);
        final Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("application/json");
        intent.putExtra(Intent.EXTRA_TITLE, "HordeLanternRT-player-report.json");
        try { startActivityForResult(intent, REQUEST_SAVE_PLAYTEST); }
        catch (final RuntimeException unavailable) {
            playtestExport.pickerCancelled(playtestPickerToken);
            playtestExportFailed(R.string.playtest_picker_failed);
        }
    }

    private void playtestExportFailed(final int message) {
        playtestStatus.setText(message);
        playtestSave.setText(R.string.playtest_retry);
        playtestSave.setEnabled(true);
        playtestEdit.setVisibility(View.VISIBLE);
    }

    private void closePlaytestReport() {
        invalidateRemotePlaytest(true);
        if (playtestExport != null) playtestExport.cancel();
        playtestReportVisible = false;
        showMainMenu(false); // Back never resumes gameplay or submits anything.
    }

    private void finishPlaytestPicker(final int resultCode, final Intent data) {
        if (!playtestReportVisible || playtestExport == null) return;
        final PlaytestReportExport owner = playtestExport;
        final long attempt = playtestPickerToken;
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            if (owner.pickerCancelled(attempt)) playtestExportFailed(R.string.playtest_cancelled);
            return;
        }
        final byte[] bytes = owner.startWrite(attempt);
        if (bytes == null) return;
        playtestStatus.setText(R.string.playtest_saving);
        final android.content.ContentResolver resolver = getApplicationContext().getContentResolver();
        final Uri destination = data.getData();
        try {
            reportExecutor.execute(() -> {
                // No note/URI/private provider exception enters logs or payload.
                final boolean completed = PlaytestReportExport.writeApproved(owner, attempt, bytes,
                        () -> resolver.openOutputStream(destination, "wt"));
                handler.post(() -> {
                    if (!playtestReportVisible || playtestExport != owner ||
                            !owner.complete(attempt, completed)) return;
                    if (completed) {
                        playtestStatus.setText(R.string.playtest_saved);
                        playtestSave.setText(R.string.playtest_save_json);
                        playtestSave.setEnabled(false);
                    } else playtestExportFailed(R.string.playtest_save_failed);
                });
            });
        } catch (RejectedExecutionException saturated) {
            owner.complete(attempt, false);
            playtestExportFailed(R.string.playtest_save_failed);
        }
    }

    private void hideMenu() {
        if(openingBenchmarkPending() || !isMenuRuntimeReady()) return;
        invalidateLookoutObjective();
        if(campaignMenuVisible || (campaignState!=null && campaignState.loadBarrier())) return;
        if (entryMenuEnabled) {
            cancelPendingEntryPlay();
            if (!menuVisible) showEntryMenu(false);
            return;
        }
        if (graphicsSceneRestoring) {
            Toast.makeText(this, "Restoring the game RT scene. Resume is available after it presents.", Toast.LENGTH_SHORT).show();
            return;
        }
        if (!benchmarkRunning) setBenchmarkStatusExpanded(false);
        if (deathOverlayVisible) {
            return;
        }
        applyInterfacePresentation();
        menuVisible = false;
        menuScrim.setVisibility(View.GONE);
        final boolean showHud = preferences.getBoolean("show_hud", true);
        menuButton.setVisibility(showHud && !controllerMode ? View.VISIBLE : View.GONE);
        attackButton.setVisibility(showHud && !controllerMode && ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) == 1 &&
                lastPlayerLifePhase == PLAYER_ALIVE
                ? View.VISIBLE : View.GONE);
        parryButton.setVisibility(showHud && !controllerMode && ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) == 1 &&
                lastPlayerLifePhase == PLAYER_ALIVE
                ? View.VISIBLE : View.GONE);
        dodgeButton.setVisibility(showHud && !controllerMode && canSendGameplayAction() ? View.VISIBLE : View.GONE);
        rtStatus.setVisibility(showHud && (InterfacePreferences.read(preferences).routineStatus ||
                ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1) ? View.VISIBLE : View.GONE);
        vitalityStatus.setVisibility(showHud && lastPlayerLifePhase == PLAYER_ALIVE ? View.VISIBLE : View.GONE);
        setGameplayPaused(false);
        refreshControllerHud();
    }

    private void showControls() {
        playSound("ui_select", 0.18f);
        entryMenuPanel = null;
        entryPlayButton = null; entrySettingsButton = null; entryMoreButton = null;
        entryMenuStatus = null; entryMenuProgress = null;
        if (entryMenuEnabled) { entryMenuSidePage = true; publishEntryMenuState(); }
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel(getString(R.string.controls), "PHONE CONTROLS");
        addBody(panel, getString(R.string.controls_help));
        addBody(panel, getString(R.string.controller_help));
        addMenuButton(panel, getString(R.string.back), () -> showMainMenu(false));
        attachPanel(panel);
    }

    private void showCredits() {
        playSound("ui_select", 0.18f);
        entryMenuPanel = null;
        entryPlayButton = null; entrySettingsButton = null; entryMoreButton = null;
        entryMenuStatus = null; entryMenuProgress = null;
        if (entryMenuEnabled) { entryMenuSidePage = true; publishEntryMenuState(); }
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel(getString(R.string.credits), "ASSET PROVENANCE");
        addLinkedBody(panel, getString(R.string.credits_body));
        addLinkedBody(panel, getString(R.string.credits_night_audio));
        addMenuButton(panel, getString(R.string.back), () -> showMainMenu(false));
        attachPanel(panel);
    }

    private void applyCombatTeachingOptions(CombatTeachingPreferences.Values values) {
        ProbeBridge.setCombatTeachingOptions(values.enabled, values.slowdown);
    }

    private void syncCombatTeachingCard(int surfaceState, boolean cardPending) {
        final boolean playing = resumed && surfaceStarted && surfaceState == 1 &&
                !menuVisible && !diagnosticsVisible && !graphicsVisible && !rtLabVisible &&
                !playtestReportVisible && !benchmarkRunning && !debugCaptureUiSuppressed &&
                !deathOverlayVisible && !endingOverlayVisible;
        if (!playing) {
            dismissCombatTeachingCard();
            return;
        }
        final long token = cardPending ? ProbeBridge.getCombatTeachingCard() : 0;
        if (token == 0) respondedCombatTeachingCard = 0;
        if (combatTeachingCardToken == token) return;
        dismissCombatTeachingCard();
        combatTeachingCardToken = token;
        if (token == 0 || token == respondedCombatTeachingCard) return;

        final int title;
        final int body;
        switch ((int) (token & 7)) {
            case 4: title = R.string.combat_card_block_title; body = R.string.combat_card_block_body; break;
            case 0: title = R.string.combat_card_parry_title; body = R.string.combat_card_parry_body; break;
            case 1: title = R.string.combat_card_dodge_title; body = R.string.combat_card_dodge_body; break;
            case 5: title = R.string.combat_card_attack_title; body = R.string.combat_card_attack_body; break;
            default: return;
        }
        clearTouchState();
        clearCombatTeachingPrompt();
        final long surfaceGeneration = surfaceRequestGeneration;
        final AlertDialog dialog = new AlertDialog.Builder(this)
                .setTitle(title).setMessage(body).setCancelable(false)
                .setPositiveButton(R.string.combat_card_continue,
                        (owner, which) -> respondToCombatTeachingCard(token, surfaceGeneration, false))
                .setNegativeButton(R.string.combat_teaching_skip,
                        (owner, which) -> respondToCombatTeachingCard(token, surfaceGeneration, true))
                .create();
        combatTeachingCardDialog = dialog;
        dialog.show();
        installControllerDialog(dialog);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).requestFocus();
    }

    private void respondToCombatTeachingCard(long token, long surfaceGeneration, boolean skip) {
        if (!resumed || surfaceRequestGeneration != surfaceGeneration ||
                combatTeachingCardToken != token || ProbeBridge.getCombatTeachingCard() != token) return;
        clearTouchState();
        if (ProbeBridge.respondToCombatTeachingCard(token, skip)) respondedCombatTeachingCard = token;
        else dismissCombatTeachingCard();
    }

    private void dismissCombatTeachingCard() {
        combatTeachingCardToken = 0;
        if (combatTeachingCardDialog != null) {
            combatTeachingCardDialog.dismiss();
            combatTeachingCardDialog = null;
        }
    }

    private boolean updateCombatTeachingPrompt(int surfaceState) {
        if (combatTeachingPrompt == null) return false;
        final long packed = ProbeBridge.getCombatTeachingState();
        syncCombatTeachingCard(surfaceState, (packed & (1L << 59)) != 0);
        final String text = CombatTeachingPreferences.prompt(packed, controllerMode);
        final boolean attackCue = CombatTeachingPreferences.attackReadability(packed) != 0;
        final boolean practiceCue=CombatTeachingPreferences.safePractice(packed) && !CombatTeachingPreferences.lessonSuppressed(packed);
        if (combatAttackCueVisible && !attackCue || combatPracticeCueVisible && !practiceCue) {
            // Never fade stale attack warnings or advertise protection after it ends.
            combatTeachingFadeText = "";
            combatTeachingFadeOpacity = 0;
            combatTeachingFadeStartedAtMs = 0L;
        }
        combatAttackCueVisible = attackCue;
        combatPracticeCueVisible = practiceCue;
        final boolean allowed = resumed && surfaceStarted && surfaceState == 1 &&
                combatTeachingCardToken == 0 &&
                preferences.getBoolean("show_hud", true) &&
                !menuVisible && !diagnosticsVisible && !graphicsVisible && !rtLabVisible &&
                !playtestReportVisible && !benchmarkRunning && !debugCaptureUiSuppressed &&
                !deathOverlayVisible && !endingOverlayVisible;
        final boolean reducedMotion = isReducedMotionEnabled();
        if (!allowed || reducedMotion && text.isEmpty()) {
            clearCombatTeachingPrompt();
            return false;
        }
        if (!text.isEmpty()) {
            combatTeachingFadeText = text;
            combatTeachingFadeOpacity = CombatTeachingPreferences.promptOpacity(packed);
            combatTeachingFadeStartedAtMs = 0L;
            combatTeachingPrompt.setText(text);
            combatTeachingPrompt.setContentDescription(CombatTeachingPreferences.description(packed, text));
            combatTeachingPrompt.setTextColor(CombatTeachingPreferences.promptColor(packed));
            combatTeachingPrompt.setAlpha(CombatTeachingPreferences.alpha(
                    combatTeachingFadeOpacity, reducedMotion));
            combatTeachingPrompt.setVisibility(View.VISIBLE);
            return CombatTeachingPreferences.needsTimelyRefresh(packed);
        }
        if (combatTeachingFadeText.isEmpty()) {
            combatTeachingPrompt.setText("");
            combatTeachingPrompt.setContentDescription("");
            combatTeachingPrompt.setVisibility(View.GONE);
            return false;
        }
        final long now = SystemClock.uptimeMillis();
        if (combatTeachingFadeStartedAtMs == 0L) combatTeachingFadeStartedAtMs = now;
        final int fadeOpacity = CombatTeachingPreferences.fadeAlpha(combatTeachingFadeOpacity,
                now - combatTeachingFadeStartedAtMs, reducedMotion);
        if (fadeOpacity == 0) {
            combatTeachingFadeText = "";
            combatTeachingFadeOpacity = 0;
            combatTeachingFadeStartedAtMs = 0L;
            combatTeachingPrompt.setText("");
            combatTeachingPrompt.setContentDescription("");
            combatTeachingPrompt.setVisibility(View.GONE);
            return false;
        }
        combatTeachingPrompt.setText(combatTeachingFadeText);
        combatTeachingPrompt.setContentDescription(combatTeachingFadeText.replace('\n', ' '));
        combatTeachingPrompt.setAlpha(CombatTeachingPreferences.alpha(fadeOpacity, false));
        combatTeachingPrompt.setVisibility(View.VISIBLE);
        return true;
    }

    private boolean combatTeachingPromptPollScheduled;
    private final Runnable combatTeachingPromptPoll = new Runnable() {
        @Override public void run() {
            combatTeachingPromptPollScheduled = false;
            if (!resumed || !surfaceAvailable || !surfaceStarted || surfaceRequestGeneration == 0) {
                clearCombatTeachingPrompt();
                return;
            }
            final int state;
            try {
                state = ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration);
            } catch (final RuntimeException | LinkageError unavailable) {
                clearCombatTeachingPrompt();
                return;
            }
            if (state != 1) {
                clearCombatTeachingPrompt();
                return;
            }
            if (updateCombatTeachingPrompt(state)) scheduleCombatTeachingPromptPoll();
        }
    };

    private void createChapterDialogueOverlay() {
        if (appRoot == null) return;
        chapterSubtitlePanel = new LinearLayout(this);
        chapterSubtitlePanel.setOrientation(LinearLayout.VERTICAL);
        chapterSubtitlePanel.setPadding(0, dp(2), 0, dp(2));
        chapterSubtitlePanel.setClickable(false);
        chapterSubtitlePanel.setFocusable(false);
        chapterSubtitlePanel.setBackground(null);

        chapterSubtitleScroll = new ScrollView(this);
        chapterSubtitleScroll.setFillViewport(true);
        chapterSubtitleScroll.setVerticalScrollBarEnabled(true);
        chapterSubtitleScroll.setOverScrollMode(View.OVER_SCROLL_IF_CONTENT_SCROLLS);
        chapterSubtitleText = new OutlinedSubtitleView(this);
        chapterSubtitleText.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        chapterSubtitleText.setGravity(Gravity.CENTER);
        chapterSubtitleText.setIncludeFontPadding(true);
        chapterSubtitleText.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
        chapterSubtitleText.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        final LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.addView(chapterSubtitleText, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        chapterSubtitleScroll.addView(content, new ScrollView.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        chapterSubtitlePanel.addView(chapterSubtitleScroll,
                new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                        ViewGroup.LayoutParams.WRAP_CONTENT));

        chapterSubtitlePanel.setVisibility(View.GONE);
        appRoot.addView(chapterSubtitlePanel, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        applyChapterSubtitleStyle();
    }

    private int chapterSubtitleBackingOpacity() {
        return Math.max(MIN_SUBTITLE_BACKING_OPACITY, Math.min(100, GraphicsPreferences.integer(
                preferences, PREF_CHAPTER_SUBTITLE_BACKING_OPACITY, DEFAULT_SUBTITLE_BACKING_OPACITY)));
    }

    private void applyChapterSubtitleStyle() {
        if (chapterSubtitlePanel == null) return;
        final boolean yellow = preferences != null &&
                InterfacePreferences.flag(preferences, PREF_CHAPTER_SUBTITLE_YELLOW, false);
        chapterSubtitleText.setTextColor(yellow ? 0xFFFFDF69 : 0xFFF2E9D8);
        if (hasChapterSubtitleBacking()) {
            final GradientDrawable backing = new GradientDrawable();
            backing.setColor(Color.argb(Math.round(chapterSubtitleBackingOpacity() * 255f / 100f), 0, 0, 0));
            backing.setCornerRadius(dp(3));
            chapterSubtitlePanel.setBackground(backing);
        } else {
            chapterSubtitlePanel.setBackground(null);
        }
        applyChapterSubtitleBasePadding();
        reflowChapterDialoguePlacement();
    }

    static int resolveChapterSubtitlePosition(int preferred, int inputMode, boolean landscape,
            int topRoom, int bottomRoom, int requiredHeight) {
        if (preferred == SUBTITLE_POSITION_TOP || preferred == SUBTITLE_POSITION_BOTTOM)
            return preferred;
        final boolean topFits = topRoom >= requiredHeight;
        final boolean bottomFits = bottomRoom >= requiredHeight;
        if (inputMode == SUBTITLE_INPUT_TOUCH) {
            // Touch keeps the upper view clear in portrait. In landscape the lower
            // region is allowed only when its measured safe area fits the whole panel.
            if (landscape && bottomFits) return SUBTITLE_POSITION_BOTTOM;
            if (topFits) return SUBTITLE_POSITION_TOP;
            return bottomFits ? SUBTITLE_POSITION_BOTTOM : SUBTITLE_POSITION_TOP;
        }
        // Keyboard, mouse, and actual controller input default below the scene;
        // use the upper region only when the measured lower region cannot fit.
        if (bottomFits) return SUBTITLE_POSITION_BOTTOM;
        if (topFits) return SUBTITLE_POSITION_TOP;
        return SUBTITLE_POSITION_BOTTOM;
    }

    static final class ChapterSubtitlePlacement {
        private long generation = Long.MIN_VALUE;
        private int inputMode = SUBTITLE_INPUT_TOUCH;
        private int position = -1;
        private int landscape = -1;

        void beginLine(long nextGeneration, int nextInputMode) {
            if (generation == nextGeneration) return;
            generation = nextGeneration;
            inputMode = nextInputMode;
            position = -1;
            landscape = -1;
        }

        int positionFor(int preferred, boolean isLandscape, int topRoom, int bottomRoom,
                int requiredHeight) {
            if (preferred == SUBTITLE_POSITION_TOP || preferred == SUBTITLE_POSITION_BOTTOM)
                return preferred;
            final int orientation = isLandscape ? 1 : 0;
            final int currentRoom = position == SUBTITLE_POSITION_TOP ? topRoom : bottomRoom;
            final int alternateRoom = position == SUBTITLE_POSITION_TOP ? bottomRoom : topRoom;
            if (position < 0 || landscape != orientation ||
                    (currentRoom < requiredHeight && alternateRoom >= requiredHeight)) {
                position = resolveChapterSubtitlePosition(SUBTITLE_POSITION_AUTO, inputMode,
                        isLandscape, topRoom, bottomRoom, requiredHeight);
                landscape = orientation;
            }
            return position;
        }

        void resetPosition() { position = -1; landscape = -1; }

        int inputModeForCurrentLine() { return inputMode; }
        long generation() { return generation; }
    }

    private static boolean isMouseSubtitleInput(MotionEvent event) {
        if (event == null || !event.isFromSource(InputDevice.SOURCE_MOUSE)) return false;
        final int action = event.getActionMasked();
        return action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE ||
                action == MotionEvent.ACTION_HOVER_MOVE || action == MotionEvent.ACTION_SCROLL ||
                action == MotionEvent.ACTION_BUTTON_PRESS;
    }

    private static boolean isTouchSubtitleInput(MotionEvent event) {
        if (event == null || event.getActionMasked() != MotionEvent.ACTION_DOWN) return false;
        if (event.isFromSource(InputDevice.SOURCE_TOUCHSCREEN)) return true;
        for (int i = 0; i < event.getPointerCount(); i++)
            if (event.getToolType(i) == MotionEvent.TOOL_TYPE_FINGER) return true;
        return false;
    }

    private void observeSubtitleInputMode(int inputMode) {
        latestSubtitleInputMode = inputMode;
    }

    static int clampChapterSubtitleSize(int percent) {
        return Math.max(80, Math.min(160, percent));
    }

    private void updateChapterDialoguePresentation(int surfaceState) {
        chapterAmbienceDialogueActive = true; // Fail closed while the coherent line is unavailable.
        if (chapterSubtitlePanel == null) return;
        final long[] state;
        final String text;
        try {
            state = ProbeBridge.getChapterDialogueState();
            if (state == null || state.length != 7) {
                chapterSubtitlePanel.setVisibility(View.GONE);
                pauseChapterVoice(true);
                return;
            }
            text = ProbeBridge.getChapterDialogueText(state[1]);
        } catch (RuntimeException | LinkageError unavailable) {
            chapterSubtitlePanel.setVisibility(View.GONE);
            pauseChapterVoice(true);
            return;
        }
        final long[] confirm;
        try { confirm = ProbeBridge.getChapterDialogueState(); }
        catch (RuntimeException | LinkageError unavailable) { pauseChapterVoice(true); return; }
        if (confirm == null || confirm.length != 7 || state[1] != confirm[1] ||
                state[6] != confirm[6] ||
                ((state[0] > 0 || state[6] != 0) && (text == null || text.isEmpty()))) {
            // The render owner published between JNI reads. Wait one poll for a coherent pair.
            pauseChapterVoice(true);
            return;
        }
        final int line = (int) state[0];
        if (line <= 0 || text == null || text.isEmpty()) {
            chapterAmbienceDialogueActive = false;
            chapterSubtitleGeneration = Long.MIN_VALUE;
            chapterDialogueSkipPendingGeneration = Long.MIN_VALUE;
            chapterSubtitlePlacement.beginLine(Long.MIN_VALUE, latestSubtitleInputMode);
            stopChapterVoice();
            if (state[6] != 0 && text != null && !text.isEmpty()) {
                final boolean hiddenByUi = !resumed || !surfaceStarted || surfaceState != 1 || menuVisible ||
                        diagnosticsVisible || graphicsVisible || rtLabVisible || benchmarkRunning ||
                        playtestReportVisible || deathOverlayVisible || endingOverlayVisible || debugMotionActive;
                if (!chapterSubtitleShowsLocalReading) {
                    chapterSubtitleText.setText(text);
                    chapterSubtitleText.setContentDescription(text.replace('\n', ' '));
                    chapterSubtitleScroll.scrollTo(0, 0);
                    final int size = clampChapterSubtitleSize(
                            preferences.getInt(PREF_CHAPTER_SUBTITLE_SIZE, 100));
                    chapterSubtitleText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20.0f * size / 100.0f);
                }
                chapterSubtitleShowsLocalReading = true;
                chapterSubtitleText.setVisibility(View.VISIBLE);
                chapterSubtitlePanel.setVisibility(hiddenByUi ? View.GONE : View.VISIBLE);
                if (!hiddenByUi) reflowChapterDialoguePlacement();
                return;
            }
            chapterSubtitleShowsLocalReading = false;
            chapterSubtitlePanel.setVisibility(View.GONE);
            chapterSubtitleText.setText("");
            chapterSubtitleScroll.scrollTo(0, 0);
            applyChapterSubtitleBasePadding();
            chapterSubtitleScroll.setVisibility(View.VISIBLE);
            return;
        }
        final long generation = state[1];
        final boolean captionFallback = state[5] != 0;
        if (chapterDialogueSkipPendingGeneration != generation)
            chapterDialogueSkipPendingGeneration = Long.MIN_VALUE;
        final boolean hiddenByUi = !resumed || !surfaceStarted || surfaceState != 1 || menuVisible ||
                diagnosticsVisible || graphicsVisible || rtLabVisible || benchmarkRunning ||
                playtestReportVisible || deathOverlayVisible || endingOverlayVisible || debugMotionActive;
        final boolean paused = state[4] != 0 || hiddenByUi;
        if (chapterDialogueSkipPendingGeneration == generation) {
            stopChapterVoice();
            chapterVoiceGeneration = generation;
        } else updateChapterVoice(line, generation, paused);
        final boolean voicePlaying = chapterVoiceGeneration == generation && chapterVoiceStream != 0;
        chapterAmbienceDialogueActive = !captionFallback || voicePlaying;
        if (chapterAmbienceDialogueActive) stopChapterAmbience();
        final boolean requiresCaption = captionFallback &&
                (!voicePlaying || preferences.getInt(PREF_CHAPTER_VOICE_VOLUME, 100) <= 0);
        final boolean subtitles = requiresCaption || preferences.getBoolean(PREF_CHAPTER_SUBTITLES, true);
        chapterSubtitleText.setVisibility(subtitles ? View.VISIBLE : View.GONE);
        if (chapterSubtitleShowsLocalReading || chapterSubtitleGeneration != generation) {
            chapterSubtitleShowsLocalReading = false;
            chapterSubtitleGeneration = generation;
            chapterSubtitlePlacement.beginLine(generation, latestSubtitleInputMode);
            chapterSubtitleOverflowReported = false;
            chapterSubtitleText.setText(text);
            chapterSubtitleText.setContentDescription(text.replace('\n', ' '));
            chapterSubtitleScroll.scrollTo(0, 0);
            final int size = clampChapterSubtitleSize(
                    preferences.getInt(PREF_CHAPTER_SUBTITLE_SIZE, 100));
            chapterSubtitleText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20.0f * size / 100.0f);
        }
        chapterSubtitlePanel.setVisibility(hiddenByUi ? View.GONE : View.VISIBLE);
        if (!hiddenByUi) reflowChapterDialoguePlacement();
    }

    private void updateChapterVoice(int line, long generation, boolean paused) {
        // SoundPool has no playback-completion callback. The shared Director advances
        // from its measured line duration; this UI never fabricates a completion event.
        if (generation != chapterVoiceGeneration) {
            stopChapterVoice();
            chapterVoicePaused = paused;
            // Paused lines remain eligible to start on resume. An unavailable or
            // not-yet-loaded asset falls back for this generation without a late start.
            if (paused) return;
            chapterVoiceGeneration = generation;
            if (soundPool == null) return;
            final Integer soundId = ChapterVoiceAssets.soundIdForLine(line, sounds);
            if (soundId == null) return;
            synchronized (loadedSounds) { if (!loadedSounds.contains(soundId)) return; }
            final long gains = ProbeBridge.getChapterDialogueStereoGains(generation);
            final float voiceGain = preferences.getInt(PREF_CHAPTER_VOICE_VOLUME, 100) / 100.0f;
            final float left = clamp(Float.intBitsToFloat((int) gains), 0.0f, 1.0f);
            final float right = clamp(Float.intBitsToFloat((int) (gains >>> 32)), 0.0f, 1.0f);
            chapterVoiceStream = soundPool.play(soundId, voiceGain * left, voiceGain * right,
                    2, 0, 1.0f);
            if (chapterVoiceStream == 0) Log.w(TAG, "Chapter voice playback could not start.");
            else if (BuildConfig.DEBUG && campaignTestNamespace != null) {
                Log.i(TAG, "HORDE_CHAPTER_VOICE_START line=" + line + " generation=" + generation +
                        " stream=" + chapterVoiceStream + " gainLeft=" + voiceGain * left +
                        " gainRight=" + voiceGain * right);
            }
            return;
        }
        if (chapterVoiceStream != 0 && chapterVoicePaused != paused) {
            if (paused) soundPool.pause(chapterVoiceStream);
            else soundPool.resume(chapterVoiceStream);
            chapterVoicePaused = paused;
        }
        if (chapterVoiceStream != 0 && !paused) {
            final long gains = ProbeBridge.getChapterDialogueStereoGains(generation);
            final float voiceGain = preferences.getInt(PREF_CHAPTER_VOICE_VOLUME, 100) / 100.0f;
            final float left = clamp(Float.intBitsToFloat((int) gains), 0.0f, 1.0f);
            final float right = clamp(Float.intBitsToFloat((int) (gains >>> 32)), 0.0f, 1.0f);
            soundPool.setVolume(chapterVoiceStream, voiceGain * left, voiceGain * right);
        }
    }

    private void pauseChapterVoice(boolean paused) {
        if (paused) stopChapterAmbience(); // A transient caption/voice publication is not a cue lifetime change.
        if (chapterVoiceStream == 0 || soundPool == null || chapterVoicePaused == paused) return;
        if (paused) soundPool.pause(chapterVoiceStream);
        else soundPool.resume(chapterVoiceStream);
        chapterVoicePaused = paused;
    }

    private void stopChapterVoice() {
        if (chapterVoiceStream != 0 && soundPool != null) soundPool.stop(chapterVoiceStream);
        chapterVoiceStream = 0;
        chapterVoicePaused = false;
        chapterVoiceGeneration = Long.MIN_VALUE;
    }

    private void reflowChapterDialoguePlacement() {
        if (chapterSubtitlePanel == null || appRoot == null ||
                chapterSubtitlePanel.getVisibility() != View.VISIBLE) return;
        final int width = appRoot.getWidth(), height = appRoot.getHeight();
        if (width <= 0 || height <= 0) return;
        int insetLeft = 0, insetTop = 0, insetRight = 0, insetBottom = 0;
        if (Build.VERSION.SDK_INT >= 23 && appRoot.getRootWindowInsets() != null) {
            final WindowInsets insets = appRoot.getRootWindowInsets();
            insetLeft = insets.getSystemWindowInsetLeft();
            insetTop = insets.getSystemWindowInsetTop();
            insetRight = insets.getSystemWindowInsetRight();
            insetBottom = insets.getSystemWindowInsetBottom();
        }
        int left = insetLeft + dp(18), right = width - insetRight - dp(18);
        int topStart = insetTop + dp(8), bottomEnd = height - insetBottom - dp(8);
        final int divider = topStart + Math.max(0, bottomEnd - topStart) * 55 / 100;
        final View[] topObstacles = {rtStatus, vitalityStatus, flaskPanel, keeperRevealTitle,
                developerOverlay, menuButton};
        final View[] bottomObstacles = {controllerPrompt, attackButton, parryButton,
                dodgeButton, interactButton, runButton, crouchButton};
        // Landscape touch controls occupy side columns, not the whole width.
        // Keep their real hit regions clear while using the open central lane.
        if (width > height && chapterSubtitlePlacement.inputModeForCurrentLine() == SUBTITLE_INPUT_TOUCH) {
            int laneLeft = left, laneRight = right;
            for (View obstacle : bottomObstacles) {
                final Rect rect = visibleRectInRoot(obstacle);
                if (rect == null) continue;
                if (rect.right <= width / 2) laneLeft = Math.max(laneLeft, rect.right + dp(8));
                else if (rect.left >= width / 2) laneRight = Math.min(laneRight, rect.left - dp(8));
            }
            if (laneRight - laneLeft >= dp(240)) { left = laneLeft; right = laneRight; }
        }
        for (View obstacle : topObstacles) {
            final Rect rect = visibleRectInRoot(obstacle);
            if (rect != null && rect.left < right && rect.right > left && rect.top < divider)
                topStart = Math.max(topStart, rect.bottom + dp(8));
        }
        for (View obstacle : bottomObstacles) {
            final Rect rect = visibleRectInRoot(obstacle);
            if (rect != null && rect.left < right && rect.right > left && rect.bottom > divider)
                bottomEnd = Math.min(bottomEnd, rect.top - dp(8));
        }
        final int panelWidth = Math.max(1, right - left);
        applyChapterSubtitleBasePadding();
        chapterSubtitleScroll.setVisibility(View.VISIBLE);
        final LinearLayout.LayoutParams scrollParams =
                (LinearLayout.LayoutParams) chapterSubtitleScroll.getLayoutParams();
        if (scrollParams.height != ViewGroup.LayoutParams.WRAP_CONTENT) {
            scrollParams.height = ViewGroup.LayoutParams.WRAP_CONTENT;
            chapterSubtitleScroll.setLayoutParams(scrollParams);
        }
        chapterSubtitlePanel.measure(View.MeasureSpec.makeMeasureSpec(panelWidth, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(0, View.MeasureSpec.UNSPECIFIED));
        final int requiredHeight = chapterSubtitlePanel.getMeasuredHeight();
        int topRoom = Math.max(0, divider - topStart);
        int bottomRoom = Math.max(0, bottomEnd - divider);
        // The divider is a placement preference, not an obstacle. A long line
        // may use the whole connected clear gap before it needs scrolling.
        if (requiredHeight > topRoom && requiredHeight > bottomRoom) {
            final int connectedRoom = Math.max(0, bottomEnd - topStart);
            topRoom = Math.max(topRoom, connectedRoom);
            bottomRoom = Math.max(bottomRoom, connectedRoom);
        }
        final int preferred = Math.max(SUBTITLE_POSITION_AUTO, Math.min(SUBTITLE_POSITION_BOTTOM,
                preferences.getInt(PREF_CHAPTER_SUBTITLE_POSITION, SUBTITLE_POSITION_AUTO)));
        final int selected = chapterSubtitlePlacement.positionFor(preferred, width > height,
                topRoom, bottomRoom, requiredHeight);
        final int selectedRoom = selected == SUBTITLE_POSITION_TOP ? topRoom : bottomRoom;
        if (requiredHeight > selectedRoom) {
            // Scroll the complete caption. A diagnostic label
            // must never displace the dialogue or consume its remaining space.
            scrollParams.height = Math.max(1, selectedRoom - chapterSubtitlePanel.getPaddingTop() -
                    chapterSubtitlePanel.getPaddingBottom());
            chapterSubtitleScroll.setLayoutParams(scrollParams);
            if (!chapterSubtitleOverflowReported) {
                Log.w(TAG, "CHAPTER_SUBTITLE_SCROLL generation=" + chapterSubtitleGeneration +
                        " position=" + selected + " requiredDp=" +
                        (requiredHeight / getResources().getDisplayMetrics().density));
                chapterSubtitleOverflowReported = true;
            }
        }
        chapterSubtitlePanel.setContentDescription(chapterSubtitleText.getContentDescription());
        final FrameLayout.LayoutParams params = (FrameLayout.LayoutParams) chapterSubtitlePanel.getLayoutParams();
        final int topMargin = selected == SUBTITLE_POSITION_TOP ? topStart : 0;
        final int bottomMargin = selected == SUBTITLE_POSITION_BOTTOM ? height - bottomEnd : 0;
        final int gravity = selected == SUBTITLE_POSITION_BOTTOM ? Gravity.BOTTOM : Gravity.TOP;
        if (params.width == panelWidth && params.height == ViewGroup.LayoutParams.WRAP_CONTENT &&
                params.gravity == gravity && params.leftMargin == left && params.rightMargin == width - right &&
                params.topMargin == topMargin && params.bottomMargin == bottomMargin) return;
        params.width = panelWidth;
        params.height = ViewGroup.LayoutParams.WRAP_CONTENT;
        params.gravity = gravity;
        params.leftMargin = left;
        params.rightMargin = width - right;
        params.topMargin = topMargin;
        params.bottomMargin = bottomMargin;
        chapterSubtitlePanel.setLayoutParams(params);
    }

    private boolean hasChapterSubtitleBacking() {
        return preferences != null && InterfacePreferences.flag(preferences, PREF_CHAPTER_SUBTITLE_BACKING, false);
    }

    private void applyChapterSubtitleBasePadding() {
        final boolean backing = hasChapterSubtitleBacking();
        final int horizontal = backing ? dp(8) : dp(2);
        final int vertical = backing ? dp(4) : dp(2);
        chapterSubtitlePanel.setPadding(horizontal, vertical, horizontal, vertical);
    }

    private Rect visibleRectInRoot(View view) {
        if (view == null || view.getVisibility() != View.VISIBLE) return null;
        ViewParent ancestor = view.getParent();
        while (ancestor instanceof View) {
            if (((View) ancestor).getVisibility() != View.VISIBLE) return null;
            ancestor = ancestor.getParent();
        }
        final Rect rect = new Rect();
        if (!view.getLocalVisibleRect(rect)) {
            // Pre-draw/layout and Robolectric may not have a window coordinate map yet.
            // The descendants are still measured in appRoot coordinates and can safely
            // constrain the panel before the first frame is attached.
            rect.set(0, 0, view.getWidth(), view.getHeight());
        }
        // Keep both operands in the view hierarchy's coordinates. A cutout-
        // inset window can have different window and physical screen origins.
        try { appRoot.offsetDescendantRectToMyCoords(view, rect); }
        catch (IllegalArgumentException notADescendant) { return null; }
        if (!rect.intersect(0, 0, appRoot.getWidth(), appRoot.getHeight())) return null;
        return rect;
    }

    private void scheduleCombatTeachingPromptPoll() {
        if (combatTeachingPromptPollScheduled) return;
        combatTeachingPromptPollScheduled = true;
        handler.postDelayed(combatTeachingPromptPoll,
                COMBAT_TEACHING_PROMPT_REFRESH_MILLISECONDS);
    }

    private void cancelCombatTeachingPromptPoll() {
        handler.removeCallbacks(combatTeachingPromptPoll);
        combatTeachingPromptPollScheduled = false;
    }

    private void clearCombatTeachingPrompt() {
        combatAttackCueVisible = false;
        combatPracticeCueVisible = false;
        combatTeachingFadeText = "";
        combatTeachingFadeOpacity = 0;
        combatTeachingFadeStartedAtMs = 0L;
        if (combatTeachingPrompt == null) return;
        combatTeachingPrompt.setText("");
        combatTeachingPrompt.setContentDescription("");
        combatTeachingPrompt.setVisibility(View.GONE);
    }

    private void showSettings() {
        if(openingBenchmarkPending()) return;
        interfaceVisible=false;
        entryMenuPanel = null;
        entryPlayButton = null; entrySettingsButton = null; entryMoreButton = null;
        entryMenuStatus = null; entryMenuProgress = null;
        if (entryMenuEnabled) { entryMenuSidePage = true; publishEntryMenuState(); }
        playSound("ui_select", 0.18f);
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel(getString(R.string.settings), "SAVED ON THIS DEVICE");
        addMenuButton(panel, getString(R.string.graphics_settings), this::openGraphics);
        addBody(panel, "Audio");

        final CheckBox soundEnabled = new CheckBox(this);
        soundEnabled.setText(R.string.sfx_enabled);
        soundEnabled.setTextColor(0xFFFFE5BA);
        soundEnabled.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        soundEnabled.setTextSize(16);
        soundEnabled.setChecked(preferences.getBoolean("sfx_enabled", true));
        soundEnabled.setMinHeight(dp(48));
        soundEnabled.setOnCheckedChangeListener((buttonView, checked) -> preferences.edit().putBoolean("sfx_enabled", checked).apply());
        panel.addView(soundEnabled, matchWrap());

        addSlider(panel, getString(R.string.sfx_volume), preferences.getInt("sfx_volume", 70), 0, 100,
                value -> preferences.edit().putInt("sfx_volume", value).apply());
        addSlider(panel, getString(R.string.dialogue_volume), preferences.getInt(PREF_CHAPTER_VOICE_VOLUME, 100), 0, 100,
                value -> {
                    preferences.edit().putInt(PREF_CHAPTER_VOICE_VOLUME, value).apply();
                    publishChapterVoicePreference();
                });
        addBody(panel, "Chapter subtitles");
        final CheckBox subtitlesEnabled = new CheckBox(this);
        subtitlesEnabled.setText("Show subtitles");
        subtitlesEnabled.setTextColor(0xFFFFE5BA);
        subtitlesEnabled.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        subtitlesEnabled.setTextSize(16);
        subtitlesEnabled.setChecked(preferences.getBoolean(PREF_CHAPTER_SUBTITLES, true));
        subtitlesEnabled.setMinHeight(dp(48));
        subtitlesEnabled.setOnCheckedChangeListener((buttonView, checked) ->
                preferences.edit().putBoolean(PREF_CHAPTER_SUBTITLES, checked).apply());
        panel.addView(subtitlesEnabled, matchWrap());
        final CheckBox subtitleYellow = new CheckBox(this);
        subtitleYellow.setText(R.string.subtitle_yellow);
        subtitleYellow.setTextColor(0xFFFFE5BA);
        subtitleYellow.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        subtitleYellow.setTextSize(16);
        subtitleYellow.setMinHeight(dp(48));
        subtitleYellow.setChecked(InterfacePreferences.flag(preferences, PREF_CHAPTER_SUBTITLE_YELLOW, false));
        subtitleYellow.setOnCheckedChangeListener((buttonView, checked) -> {
            preferences.edit().putBoolean(PREF_CHAPTER_SUBTITLE_YELLOW, checked).apply();
            applyChapterSubtitleStyle();
        });
        panel.addView(subtitleYellow, matchWrap());
        final CheckBox subtitleBacking = new CheckBox(this);
        subtitleBacking.setText("Add contrast backing behind subtitles");
        subtitleBacking.setContentDescription("Add a subtle background behind subtitles for extra contrast");
        subtitleBacking.setTextColor(0xFFFFE5BA);
        subtitleBacking.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        subtitleBacking.setTextSize(16);
        subtitleBacking.setChecked(hasChapterSubtitleBacking());
        subtitleBacking.setMinHeight(dp(48));
        subtitleBacking.setOnCheckedChangeListener((buttonView, checked) -> {
            preferences.edit().putBoolean(PREF_CHAPTER_SUBTITLE_BACKING, checked).apply();
            applyChapterSubtitleStyle();
        });
        panel.addView(subtitleBacking, matchWrap());
        addSlider(panel, getString(R.string.subtitle_backing_opacity), chapterSubtitleBackingOpacity(),
                MIN_SUBTITLE_BACKING_OPACITY, 100, value -> {
                    preferences.edit().putInt(PREF_CHAPTER_SUBTITLE_BACKING_OPACITY, value).apply();
                    applyChapterSubtitleStyle();
                });
        addSlider(panel, "Subtitle size", clampChapterSubtitleSize(
                        preferences.getInt(PREF_CHAPTER_SUBTITLE_SIZE, 100)), 80, 160,
                value -> {
                    final int size = clampChapterSubtitleSize(value);
                    preferences.edit().putInt(PREF_CHAPTER_SUBTITLE_SIZE, size).apply();
                    if (chapterSubtitleText != null) chapterSubtitleText.setTextSize(
                            TypedValue.COMPLEX_UNIT_SP, 20.0f * size / 100.0f);
                    reflowChapterDialoguePlacement();
                });
        final TextView positionLabel = new TextView(this);
        positionLabel.setText("Subtitle position");
        positionLabel.setTextColor(HordeUiTokens.PARCHMENT);
        positionLabel.setTextSize(15);
        positionLabel.setPadding(0, dp(8), 0, dp(2));
        panel.addView(positionLabel, matchWrap());
        final Spinner subtitlePosition = new Spinner(this);
        final String[] positionNames = {"Auto", "Top", "Bottom"};
        final ArrayAdapter<String> positionAdapter = new ArrayAdapter<>(this,
                android.R.layout.simple_spinner_item, positionNames);
        positionAdapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        subtitlePosition.setAdapter(positionAdapter);
        subtitlePosition.setContentDescription("Subtitle position: Auto, Top, or Bottom");
        subtitlePosition.setSelection(Math.max(SUBTITLE_POSITION_AUTO, Math.min(SUBTITLE_POSITION_BOTTOM,
                preferences.getInt(PREF_CHAPTER_SUBTITLE_POSITION, SUBTITLE_POSITION_AUTO))));
        subtitlePosition.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(android.widget.AdapterView<?> parent, View view,
                    int position, long id) {
                preferences.edit().putInt(PREF_CHAPTER_SUBTITLE_POSITION, position).apply();
                chapterSubtitlePlacement.resetPosition();
                reflowChapterDialoguePlacement();
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> parent) { }
        });
        panel.addView(subtitlePosition, matchWrap());
        addSlider(panel, getString(R.string.music_volume), musicVolumePercent(), 0, 100,
                value -> {
                    final int clamped = Math.max(0, Math.min(100, value));
                    preferences.edit().putInt(PREF_MUSIC_VOLUME, clamped).apply();
                    if (musicPlayback != null) musicPlayback.setVolumePercent(clamped);
                });
        if (BuildConfig.DEBUG && entryMenuEnabled)
            addMenuButton(panel, "Tune menu ambience", this::showMenuAmbienceTuning);
        addBody(panel, "Controls");
        addSlider(panel, getString(R.string.look_sensitivity), preferences.getInt("look_sensitivity", 100), 50, 175,
                value -> preferences.edit().putInt("look_sensitivity", value).apply());

        final CombatTeachingPreferences.Values teaching = CombatTeachingPreferences.read(preferences);
        addBody(panel, getString(R.string.combat_teaching_description));
        final CheckBox teachingEnabled = new CheckBox(this);
        teachingEnabled.setText(R.string.combat_teaching);
        teachingEnabled.setTextColor(0xFFFFE5BA);
        teachingEnabled.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        teachingEnabled.setTextSize(16);
        teachingEnabled.setChecked(teaching.enabled);
        teachingEnabled.setMinHeight(dp(48));
        teachingEnabled.setOnCheckedChangeListener((buttonView, checked) -> {
            final CombatTeachingPreferences.Values next = new CombatTeachingPreferences.Values(
                    checked, CombatTeachingPreferences.read(preferences).slowdown);
            CombatTeachingPreferences.save(preferences, next);
            applyCombatTeachingOptions(next);
        });
        panel.addView(teachingEnabled, matchWrap());

        final CheckBox teachingSlowdown = new CheckBox(this);
        teachingSlowdown.setText(R.string.combat_teaching_slowdown);
        teachingSlowdown.setTextColor(0xFFFFE5BA);
        teachingSlowdown.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        teachingSlowdown.setTextSize(16);
        teachingSlowdown.setChecked(teaching.slowdown);
        teachingSlowdown.setMinHeight(dp(48));
        teachingSlowdown.setOnCheckedChangeListener((buttonView, checked) -> {
            final CombatTeachingPreferences.Values next = new CombatTeachingPreferences.Values(
                    CombatTeachingPreferences.read(preferences).enabled, checked);
            CombatTeachingPreferences.save(preferences, next);
            applyCombatTeachingOptions(next);
        });
        panel.addView(teachingSlowdown, matchWrap());
        long teachingState=0;
        try {teachingState=ProbeBridge.getCombatTeachingState();}
        catch(RuntimeException | LinkageError unavailable) { /* Unavailable publication cannot claim Ready. */ }
        addMenuButtonRow(panel, getString(CombatTeachingPreferences.practiceActionLabelResource(teachingState)),
                ProbeBridge::requestCombatTeachingSkip,
                getString(R.string.combat_teaching_replay), () -> {
                    final CombatTeachingPreferences.Values current = CombatTeachingPreferences.read(preferences);
                    final CombatTeachingPreferences.Values next = new CombatTeachingPreferences.Values(true, current.slowdown);
                    CombatTeachingPreferences.save(preferences, next);
                    applyCombatTeachingOptions(next);
                    ProbeBridge.requestCombatTeachingReplay();
                });

        final CheckBox hapticsEnabled = new CheckBox(this);
        hapticsEnabled.setText(R.string.haptics_enabled);
        hapticsEnabled.setTextColor(0xFFFFE5BA);
        hapticsEnabled.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        hapticsEnabled.setTextSize(16);
        hapticsEnabled.setChecked(preferences.getBoolean("haptics_enabled", true));
        hapticsEnabled.setMinHeight(dp(48));
        hapticsEnabled.setOnCheckedChangeListener((buttonView, checked) -> {
            preferences.edit().putBoolean("haptics_enabled", checked).apply();
            if (checked) performHaptic(HAPTIC_SWING);
        });
        panel.addView(hapticsEnabled, matchWrap());

        final CheckBox showHud = new CheckBox(this);
        showHud.setText(R.string.show_hud);
        showHud.setTextColor(0xFFFFE5BA);
        showHud.setButtonTintList(HordeUiTokens.label(HordeUiTokens.BRASS));
        showHud.setTextSize(16);
        showHud.setChecked(preferences.getBoolean("show_hud", true));
        showHud.setMinHeight(dp(48));
        showHud.setOnCheckedChangeListener((buttonView, checked) -> preferences.edit().putBoolean("show_hud", checked).apply());
        panel.addView(showHud, matchWrap());
        addMenuButton(panel, "Interface / HUD", this::showInterfaceSettings);

        addMenuButtonRow(panel,
                getString(R.string.reset_non_graphics), () -> {
                    preferences.edit().putBoolean("sfx_enabled", true).putInt("sfx_volume", 70)
                            .putBoolean(PREF_CHAPTER_SUBTITLES, true)
                            .putInt(PREF_CHAPTER_SUBTITLE_SIZE, 100)
                            .putInt(PREF_CHAPTER_SUBTITLE_POSITION, SUBTITLE_POSITION_AUTO)
                            .putBoolean(PREF_CHAPTER_SUBTITLE_YELLOW, false)
                            .putBoolean(PREF_CHAPTER_SUBTITLE_BACKING, false)
                            .putInt(PREF_CHAPTER_SUBTITLE_BACKING_OPACITY, DEFAULT_SUBTITLE_BACKING_OPACITY)
                            .putInt(PREF_CHAPTER_VOICE_VOLUME, 100)
                            .putInt(PREF_MUSIC_VOLUME, 70).putInt("look_sensitivity", 100)
                            .putBoolean("haptics_enabled", true).putBoolean("show_hud", true)
                            .putBoolean(CombatTeachingPreferences.ENABLED, true)
                            .putBoolean(CombatTeachingPreferences.SLOWDOWN, false).apply();
                    publishChapterVoicePreference();
                    applyCombatTeachingOptions(CombatTeachingPreferences.read(preferences));
                    if (musicPlayback != null) musicPlayback.setVolumePercent(70);
                    InterfacePreferences.reset(preferences);
                    applyInterfacePresentation();
                    applyChapterSubtitleStyle();
                    showSettings();
                },
                getString(R.string.back), () -> showMainMenu(false));
        attachPanel(panel);
    }

    private void publishChapterVoicePreference() {
        ProbeBridge.setChapterVoiceEnabled(preferences.getInt(PREF_CHAPTER_VOICE_VOLUME, 100) > 0);
    }

    /** Temporary owner tuning page; never exposed by production/benchmark builds. */
    private void showMenuAmbienceTuning() {
        if (!BuildConfig.DEBUG || !entryMenuEnabled || menuAmbience == null) { showSettings(); return; }
        interfaceVisible = false;
        menuScrim.removeAllViews();
        final LinearLayout panel = createPanel("MENU AMBIENCE", "LIVE MIX TUNING");
        addBody(panel, "Adjust each sound independently. 0% silences it. Your main SFX volume still applies. Chain creaks follow occasional swing turns.");
        addSlider(panel, "Room", menuAmbienceMix[0], 0, 100, value -> setMenuAmbienceMix(0, value));
        addSlider(panel, "Chain", menuAmbienceMix[1], 0, 100, value -> setMenuAmbienceMix(1, value));
        final TextView savedStatus = new TextView(this);
        savedStatus.setText("Live changes are saved only when you press Save mix.");
        savedStatus.setTextColor(HordeUiTokens.PARCHMENT);
        savedStatus.setTextSize(15);
        savedStatus.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        savedStatus.setPadding(0, dp(8), 0, dp(8));
        panel.addView(savedStatus, matchWrap());
        addMenuButtonRow(panel, "Save mix", () -> {
            if (menuAmbienceTuningPreferences != null && menuAmbienceTuningPreferences.edit()
                    .remove("flame").putInt("room", menuAmbienceMix[0])
                    .putInt("chain", menuAmbienceMix[1]).commit()) {
                savedStatus.setText("Saved — Room: " + menuAmbienceMix[0] + "%   Chain: " + menuAmbienceMix[1] + "%");
                Log.i("HordeMenuAmbience", "saved mix room=" + menuAmbienceMix[0] + " chain=" + menuAmbienceMix[1]);
            } else savedStatus.setText("Mix could not be saved. Your live levels are still active.");
        }, getString(R.string.back), this::showSettings);
        attachPanel(panel);
    }

    private void setMenuAmbienceMix(int index, int percent) {
        menuAmbienceMix[index] = Math.max(0, Math.min(100, percent));
        if (menuAmbience != null)
            menuAmbience.setMixPercent(menuAmbienceMix[0], menuAmbienceMix[1]);
    }

    private long setNativeGraphics(GraphicsPreferences.Values values) {
        return ProbeBridge.setGraphicsSettings(values.scale, values.water, values.fire, values.cap, values.glassEnabled, values.shadow, values.mistEnabled, values.dust);
    }

    private void openGraphics() {
        setGameplayPaused(true);
        clearTouchState();
        graphicsPageViewport.reset();
        graphicsPreviewViewport.reset();
        cancelGraphicsSave();
        graphicsConfirmed = GraphicsPreferences.confirmed(preferences);
        graphicsDraft = graphicsConfirmed;
        graphicsRestoreDraftAfterPreview = null;
        graphicsPreviewImageOnly = false;
        graphicsBusy = false;
        ProbeBridge.beginGraphicsEdit(graphicsConfirmed.scale, graphicsConfirmed.water,
                graphicsConfirmed.fire, graphicsConfirmed.cap, graphicsConfirmed.glassEnabled, graphicsConfirmed.shadow, graphicsConfirmed.mistEnabled, graphicsConfirmed.dust);
        graphicsVisible = true;
        graphicsSceneRestoring = false;
        graphicsPreviewWanted = false;
        graphicsCloseAfterRevert = false;
        graphicsAwaitingRestore = false;
        graphicsRequestSerial = 0;
        graphicsPollTime = SystemClock.elapsedRealtime();
        graphicsConfirmationStarted = 0;
        showGraphicsPage();
        handler.removeCallbacks(refreshGraphics);
        handler.post(refreshGraphics);
    }

    private void showGraphicsPage() {
        if(openingBenchmarkPending()) return;
        if (graphicsPreviewWanted) { showGraphicsPreviewPage(); return; }
        final long uiBuildStartedNs = SystemClock.elapsedRealtimeNanos();
        entryMenuPanel = null; entryPlayButton = null; entrySettingsButton = null; entryMoreButton = null;
        entryMenuStatus = null; entryMenuProgress = null;
        graphicsPageViewport.remember(menuScrim);
        dismissGraphicsPreviewDetails();
        menuScrim.setBackgroundColor(0xC7080706);
        graphicsGraph = null;
        menuScrim.removeAllViews();
        final LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        final LinearLayout panel = createPanel(getString(R.string.graphics_settings), "DISPLAY / RAY TRACING");
        final GradientDrawable background = new GradientDrawable();
        background.setColor(0xF2151719); background.setCornerRadius(dp(4));
        background.setStroke(dp(1), 0xFFCFA96A); panel.setBackground(background);
        addGraphicsSelectionSummary(panel);
        if (graphicsRecoveryNotice != null) addBody(panel, graphicsRecoveryNotice);
        addGraphicsButton(panel, "Details", this::showGraphicsSettingsDetails);
        graphicsTelemetry = new TextView(this);
        graphicsTelemetry.setTextColor(0xFFF2E9D8);
        graphicsTelemetry.setTextSize(graphicsActionsUseLandscapeRow() ? 12 : 14);
        graphicsTelemetry.setSingleLine(graphicsActionsUseLandscapeRow());
        graphicsTelemetry.setMaxLines(graphicsActionsUseLandscapeRow() ? 1 : 2);
        graphicsTelemetry.setEllipsize(android.text.TextUtils.TruncateAt.END);
        graphicsTelemetry.setText("Checking RT settings");
        graphicsTelemetry.setPadding(dp(6), dp(2), dp(6), dp(2));
        addGraphicsSectionLabel(panel, "Resolution and scene");
        if (BuildConfig.TEMPORAL_UPSCALING) {
            final boolean temporal = preferences.getBoolean(GraphicsPreferences.TEMPORAL, false);
            addGraphicsButton(panel, "Upscaling on next launch: " + (temporal ? "Temporal" : "Linear"), () -> {
                preferences.edit().putBoolean(GraphicsPreferences.TEMPORAL, !temporal).apply();
                showGraphicsPage();
            });
        }
        addSlider(panel, getString(R.string.render_scale),
                GraphicsPreviewOptions.resolutionSliderPosition(graphicsDraft.scale, GraphicsPreferences.MIN_RENDER_SCALE_PERCENT),
                0, GraphicsPreviewOptions.resolutionSliderMaximum(GraphicsPreferences.MIN_RENDER_SCALE_PERCENT), value -> {
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.RESOLUTION, value);
        }, position -> GraphicsPreviewOptions.resolutionFromSlider(position, GraphicsPreferences.MIN_RENDER_SCALE_PERCENT));
        addGraphicsButton(panel, "Water: " + waterName(graphicsDraft.water), () -> {
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.WATER, (graphicsDraft.water + 1) % 3);
            showGraphicsPage();
        });
        addGraphicsButton(panel, "Fire detail: " + GraphicsPreviewOptions.fireLabel(graphicsDraft.fire), () -> {
            final int next = graphicsDraft.fire == GraphicsPreferences.FIRE_LOW ? GraphicsPreferences.FIRE_MOBILE :
                    graphicsDraft.fire == GraphicsPreferences.FIRE_MOBILE ? GraphicsPreferences.FIRE_HIGH : GraphicsPreferences.FIRE_LOW;
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.FIRE, next);
            showGraphicsPage();
        });
        addGraphicsButton(panel, "Menu / preview cap: " + graphicsDraft.cap + " Hz", () -> {
            final int next = graphicsDraft.cap == 30 ? 60 : graphicsDraft.cap == 60 ? 15 : 30;
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.CAP, next);
            showGraphicsPage();
        });
        addGraphicsSectionLabel(panel, "Lighting and effects");
        addGraphicsButton(panel, "Glass: " + (graphicsDraft.glassEnabled ? "On" : "Off"), () -> {
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.GLASS, graphicsDraft.glassEnabled ? 0 : 1);
            showGraphicsPage();
        });
        addGraphicsButton(panel, "Shadows: " + GraphicsPreviewOptions.shadowLabel(graphicsDraft.shadow), () -> {
            final int next = graphicsDraft.shadow == GraphicsPreferences.SHADOW_CURRENT ?
                    GraphicsPreferences.SHADOW_HIGHER : GraphicsPreferences.SHADOW_CURRENT;
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.SHADOW, next);
            showGraphicsPage();
        });
        addGraphicsButton(panel, "Preview shadows", () -> openGraphicsPreview(GraphicsPreviewOptions.SHADOW));
        addGraphicsButton(panel, "Mist: " + (graphicsDraft.mistEnabled ? "On" : "Off"), () -> {
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.MIST, graphicsDraft.mistEnabled ? 0 : 1);
            showGraphicsPage();
        });
        addGraphicsButton(panel, "Particles: " + GraphicsPreviewOptions.dustLabel(graphicsDraft.dust), () -> {
            graphicsDraft = GraphicsPreviewOptions.withChoice(graphicsDraft, GraphicsPreviewOptions.DUST,
                    (graphicsDraft.dust + 1) % 3);
            showGraphicsPage();
        });
        addGraphicsButton(panel, "Reset draft to mobile defaults", () -> {
            graphicsDraft = GraphicsPreferences.mobileDefaults(); showGraphicsPage();
        });
        addGraphicsButton(panel, getString(R.string.graphics_baseline), () -> {
            graphicsDraft = GraphicsPreferences.baseline(); showGraphicsPage();
        });
        addGraphicsButton(panel, "Open authored RT preview", () -> {
            openGraphicsPreview(GraphicsPreviewOptions.RESOLUTION);
        });
        final ScrollView scroller = new ScrollView(this);
        scroller.setTag("graphics-page-scroll");
        scroller.addView(panel, new ScrollView.LayoutParams(-1, -2));
        page.addView(scroller, new LinearLayout.LayoutParams(-1, 0, 1.0f));
        final LinearLayout dock = addGraphicsActionDock(page);
        dock.addView(graphicsTelemetry, 0, matchWrap());
        graphicsPanel = page;
        graphicsApply = graphicsActionButton("Apply", "graphics-page-action-apply", this::applyGraphicsSelection,
                "Apply and save these settings after a matching RT frame is presented.");
        graphicsRevert = graphicsActionButton("Restore", "graphics-page-action-restore",
                () -> requestGraphicsRevert(false), "Discard unsaved changes and restore Saved settings.");
        graphicsBack = graphicsActionButton("Back", "graphics-page-action-back",
                () -> requestGraphicsRevert(true), "Restore Saved settings and leave Graphics.");
        addGraphicsActionButtons(dock, graphicsApply, graphicsRevert, graphicsBack);
        // Scroll/reflow at system font scales. Native buttons retain minimum 48dp hit areas.
        final WindowInsets insets = menuScrim.getRootWindowInsets();
        int left = dp(16), right = dp(16), top = dp(20), bottom = dp(20);
        if (insets != null) {
            left = Math.max(left, insets.getStableInsetLeft() + dp(8));
            right = Math.max(right, insets.getStableInsetRight() + dp(8));
            top = Math.max(top, insets.getStableInsetTop() + dp(8));
            bottom = Math.max(bottom, insets.getStableInsetBottom() + dp(8));
            if (Build.VERSION.SDK_INT >= 28 && insets.getDisplayCutout() != null) {
                left = Math.max(left, insets.getDisplayCutout().getSafeInsetLeft() + dp(8));
                right = Math.max(right, insets.getDisplayCutout().getSafeInsetRight() + dp(8));
                top = Math.max(top, insets.getDisplayCutout().getSafeInsetTop() + dp(8));
                bottom = Math.max(bottom, insets.getDisplayCutout().getSafeInsetBottom() + dp(8));
            }
        }
        final int available = getResources().getDisplayMetrics().widthPixels - left - right;
        final FrameLayout.LayoutParams layout = new FrameLayout.LayoutParams(Math.min(dp(520), Math.max(dp(48), available)), -1);
        layout.gravity = Gravity.CENTER_HORIZONTAL;
        layout.setMargins(left, top, right, bottom);
        if (entryMenuEnabled) ensureEntryMenuTargets(page);
        menuScrim.addView(page, layout);
        setGraphicsEditorsEnabled(page, !graphicsBusy);
        graphicsPageViewport.restoreAfterLayout(menuScrim);
        logGraphicsUiBuild("graphics", uiBuildStartedNs);
    }

    private void addGraphicsSectionLabel(LinearLayout panel, String label) {
        final TextView heading = new TextView(this);
        heading.setText(label);
        heading.setTextColor(HordeUiTokens.BRASS);
        heading.setTextSize(12);
        heading.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
        heading.setPadding(0, dp(8), 0, dp(2));
        panel.addView(heading, matchWrap());
    }

    private LinearLayout addGraphicsActionDock(LinearLayout page) {
        final LinearLayout dock = new LinearLayout(this);
        dock.setOrientation(LinearLayout.VERTICAL);
        dock.setPadding(0, dp(4), 0, 0);
        dock.setTag("graphics-action-dock");
        page.addView(dock, new LinearLayout.LayoutParams(-1, -2));
        return dock;
    }

    private boolean graphicsActionsUseLandscapeRow() {
        final int width = getResources().getDisplayMetrics().widthPixels;
        final int height = getResources().getDisplayMetrics().heightPixels;
        final WindowInsets insets = menuScrim.getRootWindowInsets();
        int safeWidth = width;
        if (insets != null) safeWidth -= insets.getStableInsetLeft() + insets.getStableInsetRight();
        return width > height && safeWidth >= dp(540);
    }

    private void addGraphicsActionButtons(LinearLayout dock, Button... buttons) {
        // Short labels fit one native row on landscape phones, preserving more of the RT image.
        if (graphicsActionsUseLandscapeRow()) {
            addGraphicsActionRow(dock, buttons);
        } else {
            for (int i = 0; i < buttons.length; i += 2) {
                if (i + 1 < buttons.length) addGraphicsActionRow(dock, buttons[i], buttons[i + 1]);
                else addGraphicsActionRow(dock, buttons[i]);
            }
        }
    }

    private void addGraphicsActionRow(LinearLayout dock, Button... buttons) {
        final LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        final LinearLayout.LayoutParams rowLayout = new LinearLayout.LayoutParams(-1, -2);
        rowLayout.topMargin = dp(4);
        dock.addView(row, rowLayout);
        for (int i = 0; i < buttons.length; ++i) {
            final Button button = buttons[i];
            final LinearLayout.LayoutParams buttonLayout = new LinearLayout.LayoutParams(0, -2, 1.0f);
            if (i > 0) buttonLayout.leftMargin = dp(6);
            button.setMinHeight(dp(48)); button.setSingleLine(false); button.setMaxLines(2);
            button.setPadding(dp(6), dp(4), dp(6), dp(4));
            row.addView(button, buttonLayout);
        }
    }

    private Button graphicsActionButton(String label, String tag, Runnable action, String description) {
        final Button button = createMenuButton(label, action);
        button.setTag(tag);
        button.setContentDescription(description);
        button.setMinHeight(dp(48));
        button.setSingleLine(false);
        button.setMaxLines(2);
        return button;
    }

    private void addGraphicsPreviewActions(LinearLayout dock) {
        graphicsApply = graphicsActionButton("Apply", "graphics-preview-action-apply", this::applyGraphicsSelection,
                "Apply and save these preview settings after a matching RT frame is presented.");
        graphicsRevert = graphicsActionButton("Restore", "graphics-preview-action-restore",
                () -> requestGraphicsRevert(false), getString(R.string.graphics_revert));
        graphicsBack = graphicsActionButton("Back", "graphics-preview-action-back",
                this::returnFromGraphicsPreview, "Revert live settings and return to Graphics.");
        addGraphicsActionButtons(dock, graphicsApply, graphicsRevert, graphicsBack);
        graphicsApply.setEnabled(false);
    }

    private void showGraphicsSettingsDetails() {
        dismissGraphicsPreviewDetails();
        final TextView details = new TextView(this);
        details.setText("Resolution controls RT render scale. Water Off hides water. Mobile keeps water and ripples with reduced reflections and no splash droplets. High adds scene reflections and splash droplets. " +
                "Fire detail changes volume steps while preserving emitters, lights and gameplay. Menu / preview cap controls their frame cap. " +
                "Glass enables only glass supported by this build; mobile lantern panes remain absent. Shadows select Current or Higher RT sampling. " +
                "Mist toggles keeper-room ground mist; fire, smoke and electricity stay enabled. The compact authored preview has no ground mist.\n" +
                "Particles controls room motes and brief enemy-hit fragments. Standard adds forest fireflies. Low uses fewer particles and no fireflies; Off disables all.\n\n" +
                "Changing a choice edits the draft. Apply saves it automatically only after the exact requested settings appear in a successful RT presentation. " +
                "Back, Restore or backgrounding cancels an outstanding Apply. Interrupted or failed changes restore Saved settings. Preview measurements are not full-game performance guarantees." +
                (graphicsDetailedStatus.isEmpty() ? "" : "\n\nCurrent status\n" + graphicsDetailedStatus));
        details.setTextColor(HordeUiTokens.PARCHMENT);
        details.setTextSize(15);
        details.setPadding(dp(20), dp(12), dp(20), dp(12));
        final ScrollView scroll = new ScrollView(this);
        scroll.addView(details);
        final AlertDialog dialog = new AlertDialog.Builder(this).setTitle("Graphics details")
                .setView(scroll).setPositiveButton("Close details", null).create();
        graphicsDetailsDialog = dialog;
        dialog.setOnDismissListener(ignored -> {
            if (graphicsDetailsDialog == dialog) graphicsDetailsDialog = null;
        });
        dialog.show();
        installControllerDialog(dialog);
    }

    private void setGraphicsEditorsEnabled(View view, boolean enabled) {
        if (view instanceof SeekBar) view.setMinimumHeight(dp(48));
        if (view instanceof ViewGroup) {
            final ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); ++i) setGraphicsEditorsEnabled(group.getChildAt(i), enabled);
        } else if ((view instanceof SeekBar || view instanceof Button) && view != graphicsRevert && view != graphicsBack && view != graphicsDetailsButton &&
                view != graphicsImageButton && view != graphicsControlsButton) view.setEnabled(enabled);
    }

    private void publishGraphicsPreview(boolean reset) {
        ProbeBridge.setGraphicsPreview(graphicsPreviewWanted, graphicsPreviewPaused, graphicsPreviewMotion,
                graphicsPreviewCamera, reset, surfaceRequestGeneration);
    }

    private void openGraphicsPreview(int choice) {
        graphicsOriginalPreviewDraft = graphicsDraft;
        graphicsDraft = graphicsConfirmed;
        graphicsRestoreDraftAfterPreview = null;
        graphicsPreviewChoice = choice;
        graphicsPreviewImageOnly = false;
        graphicsPreviewWanted = true;
        graphicsPreviewPaused = false;
        graphicsPreviewMotion = choice == GraphicsPreviewOptions.CAP;
        graphicsPreviewCamera = GraphicsPreviewOptions.camera(choice);
        graphicsRequestSerial = 0;
        graphicsLiveChoiceError = null;
        graphicsPreviewDetailsText = "Waiting for current RT preview presentation.";
        resetGraphicsPreviewTimeline(); showGraphicsPreviewPage();
        compareGraphicsPreview(GraphicsPreviewOptions.withChoice(graphicsDraft, choice,
                GraphicsPreviewOptions.value(graphicsOriginalPreviewDraft, choice)));
    }

    private GraphicsPreferences.Values previewSelection() {
        return graphicsDraft;
    }

    private void beginGraphicsPreviewPerformanceScope() {
        final double[] old = ProbeBridge.getGraphicsPreviewPerformance();
        graphicsPreviewPerformanceEpochFloor = GraphicsPreviewOptions.performanceEpochFloor(
                graphicsPreviewPerformanceGeneration, surfaceRequestGeneration, old);
        graphicsPreviewPerformanceGeneration = surfaceRequestGeneration;
        graphicsDisplayedFps = Double.NaN; graphicsDisplayedFpsEpoch = 0; graphicsNextFpsUpdate = 0;
        graphicsPreviewDetailsText = "Waiting for current RT preview presentation.";
        graphicsPreviewDetailsSamples = new double[9];
    }

    private void resetGraphicsPreviewTimeline() {
        beginGraphicsPreviewPerformanceScope();
        publishGraphicsPreview(true);
    }

    private void compareGraphicsPreview(GraphicsPreferences.Values values) {
        cancelGraphicsSave();
        graphicsPreviewImageOnly = false;
        if (!GraphicsPreferences.markPending(preferences, values)) {
            graphicsLiveChoiceError = getString(R.string.graphics_storage_failed); return;
        }
        final long requestNs = SystemClock.elapsedRealtimeNanos();
        final long serial = ProbeBridge.compareGraphicsPreview(values.scale, values.water, values.fire,
                values.cap, values.glassEnabled, values.shadow, values.mistEnabled, values.dust, surfaceRequestGeneration);
        recordGraphicsUiRequest("compare", serial, requestNs);
        if (serial == 0) {
            graphicsLiveChoiceError = "Choice unavailable; choose Restore saved."; return;
        }
        graphicsLiveChoiceError = null;
        graphicsSubmitted = values; graphicsDraft = values; graphicsRequestSerial = serial;
        graphicsBusy = false;
        graphicsConfirmationStarted = 0;
        resetGraphicsPreviewTimeline();
        showGraphicsPreviewPage();
    }

    private String graphicsOptionLabel(int choice) {
        if (graphicsDraft == null) return GraphicsPreviewOptions.name(choice);
        switch (choice) {
            case GraphicsPreviewOptions.RESOLUTION: return "Resolution: " + GraphicsPreviewOptions.resolutionLabel(graphicsDraft.scale);
            case GraphicsPreviewOptions.WATER: return "Water: " + waterName(graphicsDraft.water);
            case GraphicsPreviewOptions.FIRE: return "Fire: " + GraphicsPreviewOptions.fireLabel(graphicsDraft.fire);
            case GraphicsPreviewOptions.GLASS: return "Glass: " + (graphicsDraft.glassEnabled ? "On" : "Off");
            case GraphicsPreviewOptions.SHADOW: return "Shadows: " + GraphicsPreviewOptions.shadowLabel(graphicsDraft.shadow);
            case GraphicsPreviewOptions.MIST: return "Mist: " + (graphicsDraft.mistEnabled ? "On" : "Off");
            case GraphicsPreviewOptions.DUST: return "Particles: " + GraphicsPreviewOptions.dustLabel(graphicsDraft.dust);
            default: return "Cap: " + graphicsDraft.cap + " Hz";
        }
    }

    private PopupMenu createGraphicsPreviewOptionMenu(Button anchor, int choice) {
        final PopupMenu popup = new PopupMenu(this, anchor);
        final int[] choices = GraphicsPreviewOptions.choices(graphicsDraft, choice);
        for (int value : choices) {
            final String label = choice == GraphicsPreviewOptions.RESOLUTION ? GraphicsPreviewOptions.resolutionLabel(value) :
                    choice == GraphicsPreviewOptions.WATER ? waterName(value) :
                    choice == GraphicsPreviewOptions.FIRE ? GraphicsPreviewOptions.fireLabel(value) :
                    choice == GraphicsPreviewOptions.SHADOW ? GraphicsPreviewOptions.shadowLabel(value) :
                    choice == GraphicsPreviewOptions.DUST ? GraphicsPreviewOptions.dustLabel(value) :
                    (choice == GraphicsPreviewOptions.GLASS || choice == GraphicsPreviewOptions.MIST) ? (value == 1 ? "On" : "Off") : value + " Hz";
            popup.getMenu().add(0,value,0,label).setCheckable(true)
                    .setChecked(value == GraphicsPreviewOptions.value(graphicsDraft,choice));
        }
        popup.setOnMenuItemClickListener(item -> {
            if (graphicsBusy || !graphicsPreviewWanted || !GraphicsPreviewOptions.presented(
                    ProbeBridge.getGraphicsSnapshot(), surfaceRequestGeneration, graphicsRequestSerial, previewSelection())) return true;
            graphicsPreviewChoice = choice;
            graphicsPreviewCamera = GraphicsPreviewOptions.camera(choice);
            graphicsPreviewMotion = choice == GraphicsPreviewOptions.CAP;
            compareGraphicsPreview(GraphicsPreviewOptions.withChoice(graphicsDraft,choice,item.getItemId()));
            return true;
        });
        return popup;
    }

    private void dismissGraphicsPreviewOptions() {
        if (graphicsOptionsPopup != null) graphicsOptionsPopup.dismiss();
        graphicsOptionsPopup = null;
    }

    private void showGraphicsPreviewOptionMenu(Button anchor, int choice) {
        dismissGraphicsPreviewOptions();
        if(controllerMode) { showControllerGraphicsChoices(anchor,choice); return; }
        final PopupMenu popup = createGraphicsPreviewOptionMenu(anchor, choice);
        graphicsOptionsPopup = popup;
        graphicsPreviewModalEpoch = graphicsPreviewDetailsSamples[0];
        popup.setOnDismissListener(ignored -> {
            if (graphicsOptionsPopup == popup) {
                graphicsOptionsPopup = null;
                requestGraphicsPreviewPresentationRefresh();
            }
        });
        popup.show();
    }

    private void showControllerGraphicsChoices(Button anchor,int choice) {
        LinearLayout panel=new LinearLayout(this); panel.setOrientation(LinearLayout.VERTICAL);
        final ScrollView optionsScroll=new ScrollView(this);optionsScroll.addView(panel);
        final AlertDialog dialog=new AlertDialog.Builder(this).setTitle(GraphicsPreviewOptions.name(choice))
                .setView(optionsScroll).setNegativeButton(R.string.back,null).create();
        final int[] choices=GraphicsPreviewOptions.choices(graphicsDraft,choice);
        Button selected=null;
        for(int value:choices) {
            String label=choice==GraphicsPreviewOptions.RESOLUTION?GraphicsPreviewOptions.resolutionLabel(value):
                    choice==GraphicsPreviewOptions.WATER?waterName(value):
                    choice==GraphicsPreviewOptions.FIRE?GraphicsPreviewOptions.fireLabel(value):
                    choice==GraphicsPreviewOptions.SHADOW?GraphicsPreviewOptions.shadowLabel(value):
                    choice==GraphicsPreviewOptions.DUST?GraphicsPreviewOptions.dustLabel(value):
                    (choice==GraphicsPreviewOptions.GLASS || choice==GraphicsPreviewOptions.MIST)?(value==1?"On":"Off"):value+" Hz";
            Button button=createMenuButton(label,() -> {
                if(graphicsBusy || !graphicsPreviewWanted || !GraphicsPreviewOptions.presented(
                        ProbeBridge.getGraphicsSnapshot(),surfaceRequestGeneration,graphicsRequestSerial,previewSelection()))return;
                dialog.dismiss();
                graphicsPreviewChoice=choice; graphicsPreviewCamera=GraphicsPreviewOptions.camera(choice);
                graphicsPreviewMotion=choice==GraphicsPreviewOptions.CAP;
                compareGraphicsPreview(GraphicsPreviewOptions.withChoice(graphicsDraft,choice,value));
            });
            panel.addView(button,menuButtonLayoutParams());
            if(value==GraphicsPreviewOptions.value(graphicsDraft,choice))selected=button;
        }
        dialog.setOnDismissListener(ignored -> {
            if(anchor.isAttachedToWindow() && anchor.isEnabled())anchor.requestFocus();
            requestGraphicsPreviewPresentationRefresh();
        });
        dialog.show(); installControllerDialog(dialog);
        if(selected!=null) { selected.setFocusableInTouchMode(true); selected.requestFocus(); }
    }

    private void requestGraphicsPreviewPresentationRefresh() {
        graphicsDisplayedFps = Double.NaN; graphicsNextFpsUpdate = 0;
        if (resumed && graphicsVisible && graphicsPreviewWanted) {
            handler.removeCallbacks(refreshGraphics);
            handler.post(refreshGraphics); // Fetch a current ACK and generation-filtered sample; never replay frozen text.
        }
    }

    private boolean graphicsPreviewModalOpen() {
        return graphicsOptionsPopup != null || graphicsDetailsDialog != null;
    }

    private void showGraphicsPreviewPage() {
        final long uiBuildStartedNs = SystemClock.elapsedRealtimeNanos();
        entryMenuPanel = null; entryPlayButton = null; entrySettingsButton = null; entryMoreButton = null;
        entryMenuStatus = null; entryMenuProgress = null;
        graphicsPreviewViewport.remember(menuScrim);
        dismissGraphicsPreviewOptions();
        dismissGraphicsPreviewDetails();
        menuScrim.setBackgroundColor(0x00000000);
        // The transparent inspection overlay still owns input; no touch reaches gameplay.
        menuScrim.setClickable(true);
        menuScrim.removeAllViews();
        graphicsSelectionSummary = null;
        if (graphicsPreviewImageOnly) {
            showGraphicsPreviewImageOnly();
            logGraphicsUiBuild("preview-image", uiBuildStartedNs);
            return;
        }
        graphicsControlsButton = null;
        final LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL); panel.setPadding(dp(8), dp(4), dp(8), dp(4));
        panel.setBackground(HordeUiTokens.plate(this, 0xEB151719, HordeUiTokens.BRASS, 1));
        graphicsPanel = panel;
        addGraphicsSelectionSummary(panel);
        graphicsTelemetry = new TextView(this);
        graphicsTelemetry.setTextColor(HordeUiTokens.PARCHMENT);
        graphicsTelemetry.setTextSize(graphicsActionsUseLandscapeRow() ? 12 : 14);
        graphicsTelemetry.setSingleLine(graphicsActionsUseLandscapeRow());
        graphicsTelemetry.setMaxLines(graphicsActionsUseLandscapeRow() ? 1 : 2);
        graphicsTelemetry.setEllipsize(android.text.TextUtils.TruncateAt.END);
        graphicsTelemetry.setContentDescription("Preview status and current graphics request details are available here.");
        // Reserve the dock's two-line status height before budgeting the viewport. Later telemetry
        // can change the text but must not unexpectedly consume the first option target.
        graphicsTelemetry.setText("Preview FPS: waiting for RT\nNot saved; choose Apply");
        final LinearLayout optionsRow = addPreviewControlRow(panel);
        for (int choice = 0; choice < graphicsOptionButtons.length; ++choice) {
            final int selectedChoice = choice;
            graphicsOptionButtons[choice] = addPreviewControl(optionsRow, graphicsOptionLabel(choice),
                    () -> showGraphicsPreviewOptionMenu(graphicsOptionButtons[selectedChoice],selectedChoice));
            graphicsOptionButtons[choice].setTag("graphics-preview-option-" + choice);
            graphicsOptionButtons[choice].setContentDescription(graphicsOptionLabel(choice) + "; choose live preview setting");
            graphicsOptionButtons[choice].setEnabled(false); // A matching current RT frame enables editing.
        }
        final LinearLayout toolsRow = addPreviewControlRow(panel);
        final String[] cameras = {"Overview", "Materials", "Glass", "Water", "Skeleton", "Mirror"};
        final Button view = addPreviewControl(toolsRow, "View", () -> {
            graphicsPreviewCamera = (graphicsPreviewCamera + 1) % cameras.length;
            resetGraphicsPreviewTimeline(); showGraphicsPreviewPage();
        });
        view.setContentDescription("View: " + cameras[graphicsPreviewCamera] + "; change preview camera");
        graphicsImageButton = addPreviewControl(toolsRow, "Image", () -> {
            graphicsPreviewImageOnly = true; showGraphicsPreviewPage();
        });
        graphicsImageButton.setContentDescription("Show image without the control strip; Controls restores it. Unconfirmed settings still revert after 15 visible seconds.");
        graphicsDetailsButton = addPreviewControl(toolsRow, "Details", this::showGraphicsPreviewDetails);
        int left = dp(8), right = dp(8), bottom = dp(8);
        final WindowInsets insets = menuScrim.getRootWindowInsets();
        if (insets != null) {
            left = Math.max(left, insets.getStableInsetLeft() + dp(8));
            right = Math.max(right, insets.getStableInsetRight() + dp(8));
            bottom = Math.max(bottom, insets.getStableInsetBottom() + dp(8));
            if (Build.VERSION.SDK_INT >= 28 && insets.getDisplayCutout() != null) {
                left = Math.max(left, insets.getDisplayCutout().getSafeInsetLeft() + dp(8));
                right = Math.max(right, insets.getDisplayCutout().getSafeInsetRight() + dp(8));
                bottom = Math.max(bottom, insets.getDisplayCutout().getSafeInsetBottom() + dp(8));
            }
        }
        final int viewportHeight = menuScrim.getHeight() > 0 ? menuScrim.getHeight() : getResources().getDisplayMetrics().heightPixels;
        final LinearLayout overlay = new LinearLayout(this);
        overlay.setOrientation(LinearLayout.VERTICAL);
        overlay.setTag("graphics-preview-overlay");
        final LinearLayout dock = addGraphicsActionDock(overlay);
        dock.addView(graphicsTelemetry, 0, matchWrap());
        addGraphicsPreviewActions(dock);
        final int overlayWidth = Math.max(dp(48), menuScrim.getWidth() > 0
                ? menuScrim.getWidth() - left - right : getResources().getDisplayMetrics().widthPixels - left - right);
        dock.measure(View.MeasureSpec.makeMeasureSpec(overlayWidth, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(viewportHeight, View.MeasureSpec.UNSPECIFIED));
        panel.measure(View.MeasureSpec.makeMeasureSpec(overlayWidth, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(viewportHeight, View.MeasureSpec.UNSPECIFIED));
        panel.layout(0, 0, overlayWidth, panel.getMeasuredHeight());
        final int standardOverlayHeight = GraphicsPreviewOptions.maximumOverlayHeight(viewportHeight, bottom);
        final View optionStrip = (View)optionsRow.getParent();
        // Include the whole strip's padding and scrollbar in the visible viewport;
        // budgeting only its button clipped the scroll affordance at large font sizes.
        final int keepOptionVisibleHeight = dock.getMeasuredHeight() + optionStrip.getBottom() + dp(4);
        final int preservePreviewCap = Math.max(1, viewportHeight * 60 / 100 - bottom);
        final int overlayHeight = Math.min(preservePreviewCap,
                Math.max(standardOverlayHeight, keepOptionVisibleHeight));
        final ScrollView scroller = new GraphicsPreviewControlsScrollView(this, overlayHeight);
        scroller.setTag("graphics-preview-scroll");
        scroller.addView(panel, new ScrollView.LayoutParams(-1, -2));
        overlay.addView(scroller, 0, new LinearLayout.LayoutParams(-1, 0, 1.0f));
        final FrameLayout.LayoutParams layout = new FrameLayout.LayoutParams(-1,
                overlayHeight);
        layout.gravity = Gravity.BOTTOM; layout.setMargins(left, 0, right, bottom);
        if (entryMenuEnabled) ensureEntryMenuTargets(overlay);
        menuScrim.addView(overlay, layout);
        setGraphicsEditorsEnabled(panel, !graphicsBusy);
        for (Button option : graphicsOptionButtons) option.setEnabled(false);
        graphicsPreviewViewport.restoreAfterLayout(menuScrim);
        logGraphicsUiBuild("preview", uiBuildStartedNs);
    }

    private long requestTimedGraphicsApply(GraphicsPreferences.Values values) {
        final long requestNs = SystemClock.elapsedRealtimeNanos();
        final long serial = ProbeBridge.applyGraphicsSettings(values.scale, values.water, values.fire,
                values.cap, values.glassEnabled, values.shadow, values.mistEnabled, values.dust, surfaceRequestGeneration);
        recordGraphicsUiRequest("apply", serial, requestNs);
        return serial;
    }

    private long requestTimedGraphicsRevert() {
        final long requestNs = SystemClock.elapsedRealtimeNanos();
        final long serial = ProbeBridge.revertGraphicsSettings(surfaceRequestGeneration);
        recordGraphicsUiRequest("restore", serial, requestNs);
        return serial;
    }

    private void recordGraphicsUiRequest(String action, long serial, long requestNs) {
        final long returnedNs = SystemClock.elapsedRealtimeNanos();
        Log.i("HordeGraphicsLatency", "UI_REQUEST action=" + action + " serial=" + serial +
                " generation=" + surfaceRequestGeneration + " request_elapsed_ns=" + requestNs +
                " returned_elapsed_ns=" + returnedNs + " jni_wall_ms=" + (returnedNs - requestNs) / 1.0e6);
        graphicsLatencySerial = serial;
        graphicsLatencyRequestNs = requestNs;
        graphicsLatencyPollCount = 0;
        graphicsLatencyMaxPollLatenessNs = 0;
    }

    private void logGraphicsUiBuild(String page, long startNs) {
        Log.i("HordeGraphicsLatency", "UI_BUILD page=" + page + " serial=" + graphicsRequestSerial +
                " generation=" + surfaceRequestGeneration + " build_wall_ms=" +
                (SystemClock.elapsedRealtimeNanos() - startNs) / 1.0e6 +
                " root_children=" + menuScrim.getChildCount());
    }

    private void scheduleGraphicsPoll(Runnable poll) {
        graphicsLatencyPollDueNs = SystemClock.elapsedRealtimeNanos() + 250000000L;
        handler.postDelayed(poll, 250);
    }

    private LinearLayout addPreviewControlRow(LinearLayout panel) {
        final HorizontalScrollView scroll = new HorizontalScrollView(this);
        scroll.setTag("graphics-preview-row-" + panel.getChildCount());
        scroll.setHorizontalScrollBarEnabled(true);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.setScrollbarFadingEnabled(false);
        scroll.setScrollBarStyle(View.SCROLLBARS_INSIDE_INSET);
        scroll.setScrollBarSize(dp(6));
        scroll.setPadding(0, 0, 0, dp(8)); // Keep the persistent bar below the full-size button targets.
        if (Build.VERSION.SDK_INT >= 29) {
            scroll.setHorizontalScrollbarThumbDrawable(new ColorDrawable(HordeUiTokens.BRASS));
            scroll.setHorizontalScrollbarTrackDrawable(new ColorDrawable(HordeUiTokens.IRON));
        }
        scroll.setContentDescription("Preview actions; scroll horizontally for more controls");
        final LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL);
        scroll.addView(row, new HorizontalScrollView.LayoutParams(-2, -2));
        final LinearLayout.LayoutParams layout = new LinearLayout.LayoutParams(-1, -2);
        layout.topMargin = dp(4); panel.addView(scroll, layout); return row;
    }

    private void returnFromGraphicsPreview() {
        graphicsPreviewImageOnly = false;
        graphicsRestoreDraftAfterPreview = graphicsOriginalPreviewDraft;
        requestGraphicsRevert(false);
        graphicsPreviewWanted = false; graphicsSceneRestoring = true;
        publishGraphicsPreview(false); showGraphicsPage();
    }

    private void showGraphicsPreviewImageOnly() {
        final LinearLayout host = new LinearLayout(this); host.setOrientation(LinearLayout.VERTICAL);
        graphicsPanel = host;
        int left = dp(8), top = dp(8), right = dp(8), bottom = dp(8);
        final WindowInsets insets = menuScrim.getRootWindowInsets();
        if (insets != null) {
            left = Math.max(left, insets.getStableInsetLeft() + dp(8));
            top = Math.max(top, insets.getStableInsetTop() + dp(8));
            right = Math.max(right, insets.getStableInsetRight() + dp(8));
            bottom = Math.max(bottom, insets.getStableInsetBottom() + dp(8));
            if (Build.VERSION.SDK_INT >= 28 && insets.getDisplayCutout() != null) {
                left = Math.max(left, insets.getDisplayCutout().getSafeInsetLeft() + dp(8));
                top = Math.max(top, insets.getDisplayCutout().getSafeInsetTop() + dp(8));
                right = Math.max(right, insets.getDisplayCutout().getSafeInsetRight() + dp(8));
                bottom = Math.max(bottom, insets.getDisplayCutout().getSafeInsetBottom() + dp(8));
            }
        }
        host.setPadding(left, top, right, bottom);
        final LinearLayout row = new LinearLayout(this); row.setOrientation(LinearLayout.HORIZONTAL);
        host.addView(row, new LinearLayout.LayoutParams(-1, -2));
        graphicsControlsButton = addPreviewControl(row, "Controls", () -> {
            graphicsPreviewImageOnly = false; showGraphicsPreviewPage();
        });
        graphicsControlsButton.setContentDescription("Show graphics controls. Image inspection does not save; unconfirmed settings still revert after 15 visible seconds.");
        host.addView(new View(this), new LinearLayout.LayoutParams(0, 0, 1.0f));
        final LinearLayout dock = addGraphicsActionDock(host);
        addGraphicsPreviewActions(dock);
        menuScrim.addView(host, new FrameLayout.LayoutParams(-1, -1));
        graphicsControlsButton.requestFocus();
    }

    private Button addPreviewControl(LinearLayout row, String text, Runnable action) {
        final Button button = createMenuButton(text, action);
        button.setTag("graphics-preview-action-" + text);
        button.setSingleLine(true); button.setMinWidth(dp(48)); button.setMinHeight(dp(48));
        button.setMinimumWidth(dp(48)); button.setMinimumHeight(dp(48));
        button.setPadding(dp(12), dp(8), dp(12), dp(8));
        final LinearLayout.LayoutParams layout = new LinearLayout.LayoutParams(-2, -2);
        if (row.getChildCount() != 0) layout.leftMargin = dp(8);
        row.addView(button, layout); return button;
    }

    private void dismissGraphicsPreviewDetails() {
        dismissGraphicsPreviewOptions();
        if (graphicsDetailsDialog != null) graphicsDetailsDialog.dismiss();
        graphicsDetailsDialog = null; graphicsDetailsTelemetry = null; graphicsDetailsPanel = null; graphicsGraph = null;
    }

    private void showGraphicsPreviewDetails() {
        graphicsPreviewImageOnly = false;
        dismissGraphicsPreviewDetails();
        final LinearLayout panel = new LinearLayout(this); panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(16), dp(12), dp(16), dp(12));
        panel.setBackgroundColor(HordeUiTokens.CHARCOAL); graphicsDetailsPanel = panel;
        graphicsDetailsTelemetry = new TextView(this);
        graphicsDetailsTelemetry.setTextColor(HordeUiTokens.PARCHMENT); graphicsDetailsTelemetry.setTextSize(15);
        graphicsDetailsTelemetry.setText(graphicsPreviewDetailsText); panel.addView(graphicsDetailsTelemetry, matchWrap());
        if (graphicsRecoveryNotice != null) addBody(panel, graphicsRecoveryNotice);
        graphicsGraph = new PreviewTimingGraphView(this);
        graphicsGraph.setSamples(graphicsPreviewDetailsSamples);
        panel.addView(graphicsGraph, new LinearLayout.LayoutParams(-1, dp(56)));
        addBody(panel, "Choose settings directly in this scene. Each choice retains the other live settings. Preview changes do not save. " +
                "Apply saves the selected settings after their matching RT frame is presented. Restore or Back cancels unsaved changes. " +
                "Preview FPS counts successful RT swapchain presents per second, not display scanout FPS or full-game performance. Image hides the strip; Controls restores it.");
        addBody(panel, "Timing display is a snapshot while Details is open. Rendering and measurement continue; closing Details refreshes the display.");
        final Button pause = addGraphicsButton(panel, graphicsPreviewPaused ? "Resume preview animation" : "Pause preview animation", () -> {
            graphicsPreviewPaused = !graphicsPreviewPaused; publishGraphicsPreview(false);
            dismissGraphicsPreviewDetails(); showGraphicsPreviewDetails();
        });
        pause.setEnabled(!graphicsBusy);
        addGraphicsButton(panel, "Reset timeline", this::resetGraphicsPreviewTimeline);
        addGraphicsButton(panel, graphicsPreviewMotion ? "Stop motion test" : "Start motion test", () -> {
            graphicsPreviewMotion = !graphicsPreviewMotion; resetGraphicsPreviewTimeline();
            dismissGraphicsPreviewDetails(); showGraphicsPreviewDetails();
        });
        final ScrollView scroller = new ScrollView(this); scroller.addView(panel);
        final AlertDialog dialog = new AlertDialog.Builder(this).setTitle("Preview details")
                .setView(scroller).setPositiveButton("Close details", null).create();
        graphicsDetailsDialog = dialog;
        graphicsPreviewModalEpoch = graphicsPreviewDetailsSamples[0];
        dialog.setOnDismissListener(ignored -> {
            if (graphicsDetailsDialog == dialog) {
                graphicsDetailsDialog = null; graphicsDetailsTelemetry = null; graphicsDetailsPanel = null; graphicsGraph = null;
                requestGraphicsPreviewPresentationRefresh();
            }
        });
        dialog.show();
        installControllerDialog(dialog); setGraphicsEditorsEnabled(panel, !graphicsBusy);
    }

    private void refreshGraphicsPreviewTelemetry(long[] applied, String settingsText) {
        settingsText += "\nKeeper room mist; this preview has no ground mist. Off preserves fire, smoke and electricity.";
        final String accessibleSettings = graphicsLiveChoiceError == null ? settingsText :
                graphicsLiveChoiceError + "\n" + settingsText;
        updateGraphicsTelemetryAccessibilityDetails(accessibleSettings);
        graphicsDetailedStatus = accessibleSettings;
        if ((applied[14] & 64) != 0 && GraphicsPreferences.presented(applied, surfaceRequestGeneration) &&
                applied[19] == expectedGraphicsReturnProfile()) {
            graphicsPreviewWanted = false;
            graphicsPreviewDetailsSamples = new double[9];
            graphicsPreviewDetailsText = "Preview unavailable; the game scene was restored.";
            graphicsRecoveryNotice = "Preview could not be created; the previous game scene was restored.";
            showGraphicsPage(); return;
        }
        if ((applied[14] & 64) != 0 && GraphicsPreferences.presented(applied, surfaceRequestGeneration) &&
                applied[19] == 1 && applied[0] == graphicsRequestSerial &&
                !GraphicsPreferences.matchesEffective(applied, previewSelection())) {
            dismissGraphicsPreviewDetails();
            graphicsLiveChoiceError = "Choice could not be used. The previous scene was restored; choose Restore saved.";
            graphicsPreviewDetailsSamples = new double[9];
            graphicsDisplayedFps = Double.NaN;
            setGraphicsPreviewStatus("Preview FPS: unavailable\nChoice failed; Restore saved");
            graphicsPreviewDetailsText = graphicsLiveChoiceError + "\n" + settingsText;
            return; // The restored tuple is honest evidence, not an ACK for the failed candidate.
        }
        // Only presentation updates freeze: ACK/failure/lifecycle handling remains operational.
        if (graphicsPreviewModalOpen()) {
            final double[] current = ProbeBridge.getGraphicsPreviewPerformance();
            final boolean changedScope = graphicsPreviewModalEpoch > 0 && current != null && current.length >= 9 &&
                    current[0] > 0 && current[0] != graphicsPreviewModalEpoch;
            if (!GraphicsPreviewOptions.presented(applied, surfaceRequestGeneration, graphicsRequestSerial, previewSelection()) || changedScope) {
                dismissGraphicsPreviewDetails();
                graphicsPreviewDetailsSamples = new double[9];
                graphicsPreviewDetailsText = "Waiting for current RT preview presentation.";
            } else return; // Native measurements and visible confirmation timeout still advance.
        }
        if (!GraphicsPreferences.presented(applied, surfaceRequestGeneration) || applied[19] != 1) {
            setGraphicsPreviewStatus("Preview FPS: waiting for RT");
            graphicsPreviewDetailsText = "Loading actual RT preview...\n" + settingsText;
            graphicsPreviewDetailsSamples = new double[9];
            if (graphicsDetailsTelemetry != null) graphicsDetailsTelemetry.setText(graphicsPreviewDetailsText);
            if (graphicsGraph != null) graphicsGraph.setSamples(new double[9]);
            return;
        }
        final boolean matching = GraphicsPreviewOptions.presented(applied, surfaceRequestGeneration,
                graphicsRequestSerial, previewSelection());
        final String state = graphicsLiveChoiceError != null ? "choice unavailable; Restore saved" : applied[2] == 2 && matching ? "Applying and saving" : matching ?
                (graphicsConfirmed != null && graphicsDraft.same(graphicsConfirmed) ? "Saved settings shown" : "Not saved; choose Apply") :
                (applied[14] & 64) != 0 ? "unavailable; previous output retained" : "waiting for RT";
        final String[] cameras = {"Overview", "Materials", "Glass", "Water", "Skeleton", "Mirror"};
        final double[] p = matching ? ProbeBridge.getGraphicsPreviewPerformance() : null;
        final boolean currentTiming = matching && GraphicsPreviewOptions.currentPerformance(p, graphicsPreviewPerformanceEpochFloor);
        final long now = SystemClock.elapsedRealtime();
        if (currentTiming && (Double.isNaN(graphicsDisplayedFps) || graphicsDisplayedFpsEpoch != p[0] || now >= graphicsNextFpsUpdate)) {
            graphicsDisplayedFps = p[1]; graphicsDisplayedFpsEpoch = p[0]; graphicsNextFpsUpdate = now + 1000;
        }
        final String fps = currentTiming ? String.format(Locale.US,"%.1f",graphicsDisplayedFps) : "waiting for RT";
        setGraphicsPreviewStatus("Preview FPS: " + fps + "\n" + cameras[graphicsPreviewCamera] + " · " + state);
        if (!matching) {
            graphicsPreviewDetailsText = "Waiting for these settings' current RT presentation.\n" + settingsText;
            graphicsPreviewDetailsSamples = new double[9];
            if (graphicsLiveChoiceError != null) graphicsPreviewDetailsText += "\n" + graphicsLiveChoiceError;
            if (graphicsDetailsTelemetry != null) graphicsDetailsTelemetry.setText(graphicsPreviewDetailsText);
            if (graphicsGraph != null) graphicsGraph.setSamples(new double[9]);
            return;
        }
        if (!currentTiming) {
            graphicsPreviewDetailsText = settingsText + "\nWaiting for current-epoch preview timing and allocations.";
            graphicsPreviewDetailsSamples = new double[9];
            if (graphicsDetailsTelemetry != null) graphicsDetailsTelemetry.setText(graphicsPreviewDetailsText);
            if (graphicsGraph != null) graphicsGraph.setSamples(new double[9]);
            return;
        }
        final String gpu = p[4] < 0 ? "unavailable" : String.format(Locale.US, "%.2f ms", p[4]);
        final String deviceLocal = p[5] < 0 ? "unavailable" : String.format(Locale.US, "%.2f MiB", p[5]/1048576.0);
        final String hostVisible = p[6] < 0 ? "unavailable" : String.format(Locale.US, "%.2f MiB", p[6]/1048576.0);
        graphicsPreviewDetailsText = "Preview scene performance\n" + settingsText + String.format(Locale.US,
                "\nRT successful presents/s: %.1f\nStable loop: %.2f ms / CPU render call: %.2f ms / GPU: %s" +
                "\nCap: %d Hz / transitions in graph: %.0f\nTracked scene device-local: %s; host-visible: %s" +
                "\nAllocation classifications may overlap. GPU budget/residency unavailable." +
                "\nSuccessful swapchain presents are not display scanout FPS. Preview is not a full-game benchmark.",
                p[1], p[2], p[3], gpu, applied[6], p[7], deviceLocal, hostVisible);
        if (graphicsLiveChoiceError != null) graphicsPreviewDetailsText += "\n" + graphicsLiveChoiceError;
        graphicsPreviewDetailsSamples = p;
        if (graphicsDetailsTelemetry != null) graphicsDetailsTelemetry.setText(graphicsPreviewDetailsText);
        if (graphicsGraph != null) graphicsGraph.setSamples(p);
    }

    private boolean updateGraphicsTelemetryAccessibilityDetails(CharSequence details) {
        if (graphicsTelemetry == null || android.text.TextUtils.equals(
                details, graphicsTelemetry.getContentDescription())) return false;
        graphicsTelemetry.setContentDescription(details);
        return true;
    }

    private void setGraphicsPreviewStatus(String status) {
        // Keep native 4 Hz sampling without repeated accessibility/text events or FPS label flicker.
        if (graphicsActionsUseLandscapeRow()) status = status.replace('\n', '·');
        if (!graphicsPreviewModalOpen() && !status.contentEquals(graphicsTelemetry.getText())) graphicsTelemetry.setText(status);
    }

    private Button addGraphicsButton(LinearLayout panel, String text, Runnable action) {
        final Button button = createMenuButton(text, action);
        final int separator = text.indexOf(':');
        button.setTag("graphics-page-action-" + (separator < 0 ? text : text.substring(0, separator)));
        button.setMinHeight(dp(48)); button.setTextColor(0xFFF2E9D8);
        final LinearLayout.LayoutParams layout = new LinearLayout.LayoutParams(-1, -2);
        layout.topMargin = dp(8); panel.addView(button, layout); return button;
    }

    private String waterName(int quality) { return quality == 2 ? "High" : quality == 1 ? "Mobile" : "Off"; }

    private void cancelGraphicsSave() {
        graphicsSaveSerial = 0;
        graphicsSaveGeneration = 0;
    }

    private void applyGraphicsSelection() {
        // Revalidate stale/programmatic clicks against the current native state as well as UI state.
        if (!graphicsVisible || !resumed || graphicsApply == null || !graphicsApply.isEnabled() ||
                graphicsBusy || graphicsAwaitingRestore || graphicsSceneRestoring || graphicsSaveSerial != 0 ||
                ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1) return;
        final long[] applied = ProbeBridge.getGraphicsSnapshot();
        if (applied == null || applied.length != 28 || applied[2] == 1 || applied[2] == 2 || applied[2] == 4) return;
        if (graphicsPreviewWanted && (graphicsLiveChoiceError != null ||
                !GraphicsPreviewOptions.presented(applied, surfaceRequestGeneration, graphicsRequestSerial, previewSelection()))) return;
        final GraphicsPreferences.Values candidate = graphicsDraft;
        if (!GraphicsPreferences.markPending(preferences, candidate)) {
            graphicsTelemetry.setText(R.string.graphics_storage_failed);
            return;
        }
        graphicsSubmitted = candidate;
        graphicsRequestSerial = requestTimedGraphicsApply(candidate);
        if (graphicsRequestSerial == 0) {
            graphicsTelemetry.setText(R.string.graphics_not_ready);
            return; // Retain the durable recovery marker, without a save intent.
        }
        graphicsSaveSerial = graphicsRequestSerial;
        graphicsSaveGeneration = surfaceRequestGeneration;
        graphicsBusy = true;
        graphicsConfirmationStarted = 0;
        if (graphicsPreviewWanted) resetGraphicsPreviewTimeline();
        setGraphicsEditorsEnabled(graphicsPanel, false);
    }

    private void confirmGraphicsSelection() {
        if (!graphicsVisible || !resumed || graphicsAwaitingRestore || graphicsSaveSerial == 0 ||
                graphicsSaveSerial != graphicsRequestSerial || graphicsSaveGeneration != surfaceRequestGeneration) return;
        cancelGraphicsSave(); // Consume once, including native/storage rejection.
        if (!ProbeBridge.confirmGraphicsSettings(graphicsRequestSerial, surfaceRequestGeneration)) {
            requestGraphicsRevert(false);
            return;
        }
        if (GraphicsPreferences.confirm(preferences, graphicsSubmitted)) {
            graphicsConfirmed = graphicsSubmitted; graphicsDraft = graphicsSubmitted;
            updateGraphicsSelectionSummary(true);
            Toast.makeText(this, "Graphics saved: " + GraphicsPreviewOptions.resolutionLabel(graphicsConfirmed.scale) + " resolution", Toast.LENGTH_LONG).show();
        } else {
            // A storage failure must also rebase the native session: otherwise
            // a later Back/Revert would restore its unsaved committed candidate.
            ProbeBridge.beginGraphicsEdit(graphicsConfirmed.scale, graphicsConfirmed.water,
                    graphicsConfirmed.fire, graphicsConfirmed.cap, graphicsConfirmed.glassEnabled, graphicsConfirmed.shadow, graphicsConfirmed.mistEnabled, graphicsConfirmed.dust);
            if (graphicsPreviewWanted) {
                // Match the actual restored tuple; the original outside draft remains separate.
                graphicsDraft = graphicsConfirmed;
                resetGraphicsPreviewTimeline();
            }
            graphicsAwaitingRestore = true;
            graphicsBusy = true;
            graphicsRequestSerial = ProbeBridge.revertGraphicsSettings(surfaceRequestGeneration);
            if (graphicsRequestSerial == 0) { graphicsRequestSerial = setNativeGraphics(graphicsConfirmed); graphicsRecovering = true; }
            Toast.makeText(this, R.string.graphics_save_failed, Toast.LENGTH_LONG).show();
        }
        graphicsConfirmationStarted = 0;
    }

    private void saveInterface(InterfacePreferences.Values values) {
        if(!InterfacePreferences.save(preferences,values)) {
            Toast.makeText(this,"Interface settings could not be saved.",Toast.LENGTH_LONG).show(); return;
        }
        applyInterfacePresentation(); showInterfaceSettings();
    }

    private void showInterfaceSettings() {
        interfaceVisible=true;
        menuScrim.removeAllViews();
        final InterfacePreferences.Values v=InterfacePreferences.read(preferences);
        final LinearLayout panel=createPanel("Interface / HUD","PRESENTATION ONLY");
        addBody(panel,"Preview the paused action cluster below. Move/look sides and action timing stay the same.");
        final LinearLayout preview=createInterfaceControlPreview(v);
        panel.addView(preview,matchWrap());
        addMenuButton(panel,"Presentation: "+(v.compact?"Compact":"Comfortable"),() -> {
            InterfacePreferences.Values current=InterfacePreferences.read(preferences);
            saveInterface(new InterfacePreferences.Values(!current.compact,current.scale,current.opacity,current.strongerBacking,current.routineStatus,current.reducedMotion));
        });
        addSlider(panel,"Control scale",v.scale,85,110,value -> {
            InterfacePreferences.Values current=InterfacePreferences.read(preferences);
            InterfacePreferences.Values next=new InterfacePreferences.Values(current.compact,value,current.opacity,current.strongerBacking,current.routineStatus,current.reducedMotion);
            InterfacePreferences.saveLive(preferences,next);
            applyInterfacePresentation(); updateInterfaceControlPreview(preview,next);
        });
        addSlider(panel,"Backing opacity",v.opacity,55,95,value -> {
            InterfacePreferences.Values current=InterfacePreferences.read(preferences);
            InterfacePreferences.Values next=new InterfacePreferences.Values(current.compact,current.scale,value,current.strongerBacking,current.routineStatus,current.reducedMotion);
            InterfacePreferences.saveLive(preferences,next);
            applyInterfacePresentation();
            updateInterfaceControlPreview(preview,next);
        });
        addMenuButton(panel,"Stronger backing: "+(v.strongerBacking?"On":"Off"),() -> {
            InterfacePreferences.Values current=InterfacePreferences.read(preferences);
            saveInterface(new InterfacePreferences.Values(current.compact,current.scale,current.opacity,!current.strongerBacking,current.routineStatus,current.reducedMotion));
        });
        addMenuButton(panel,"Routine RT status: "+(v.routineStatus?"Shown":"Hidden"),() -> {
            InterfacePreferences.Values current=InterfacePreferences.read(preferences);
            saveInterface(new InterfacePreferences.Values(current.compact,current.scale,current.opacity,current.strongerBacking,!current.routineStatus,current.reducedMotion));
        });
        addMenuButton(panel,getString(R.string.reduced_motion)+": "+
                getString(v.reducedMotion?R.string.preference_on:R.string.preference_off),() -> {
            InterfacePreferences.Values current=InterfacePreferences.read(preferences);
            saveInterface(new InterfacePreferences.Values(current.compact,current.scale,current.opacity,
                    current.strongerBacking,current.routineStatus,!current.reducedMotion));
        });
        addBody(panel,"Labels and focus outlines remain opaque. Startup, unsupported-device and error diagnostics remain available.");
        addMenuButtonRow(panel,"Reset Interface only",() -> {
            if(InterfacePreferences.reset(preferences)) { applyInterfacePresentation(); showInterfaceSettings(); }
        },getString(R.string.back),this::showSettings);
        attachPanel(panel);
    }

    private LinearLayout createInterfaceControlPreview(InterfacePreferences.Values values) {
        final LinearLayout preview=new LinearLayout(this) {
            private int measuredPreviewWidth=-1;
            @Override protected void onMeasure(int widthMeasureSpec,int heightMeasureSpec) {
                final int width=View.MeasureSpec.getSize(widthMeasureSpec)-getPaddingLeft()-getPaddingRight();
                if(View.MeasureSpec.getMode(widthMeasureSpec)!=View.MeasureSpec.UNSPECIFIED &&
                        width!=measuredPreviewWidth && getTag() instanceof InterfacePreferences.Values) {
                    measuredPreviewWidth=width;
                    // Reflow before measuring children; do not replace laid-out children after layout.
                    updateInterfaceControlPreview(this,(InterfacePreferences.Values)getTag(),Math.max(dp(48),width));
                }
                super.onMeasure(widthMeasureSpec,heightMeasureSpec);
            }
        };
        preview.setOrientation(LinearLayout.VERTICAL);
        preview.setContentDescription("Paused control layout preview");
        preview.setPadding(0,dp(12),0,dp(12));
        updateInterfaceControlPreview(preview,values);
        return preview;
    }

    private void updateInterfaceControlPreview(LinearLayout preview,InterfacePreferences.Values values) {
        final int available=preview.getWidth()>0?preview.getWidth():
                Math.max(dp(48),getResources().getDisplayMetrics().widthPixels-dp(88));
        updateInterfaceControlPreview(preview,values,available);
    }

    private void updateInterfaceControlPreview(LinearLayout preview,InterfacePreferences.Values values,int available) {
        preview.setTag(values);
        preview.removeAllViews();
        final Button swing=new Button(this),parry=new Button(this),dodge=new Button(this),interact=new Button(this),light=new Button(this);
        swing.setText(R.string.swing); parry.setText(R.string.parry); dodge.setText(R.string.dodge);
        interact.setText(R.string.interact); light.setText(R.string.raise_lantern);
        UiControlLayout.apply(this,values,swing,parry,dodge,interact,light,0,0,available);
        for(Button button:new Button[]{swing,parry,dodge,interact,light}) {
            final ViewGroup.LayoutParams nominal=button.getLayoutParams();
            button.setAllCaps(false); button.setTextSize(17);
            button.setSingleLine(true); button.setHorizontallyScrolling(false); button.setEllipsize(null);
            button.setIncludeFontPadding(false); button.setPadding(dp(12),dp(8),dp(12),dp(8));
            button.setClickable(false); button.setFocusable(false);
            button.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            styleGameplayActionButton(button,interfaceBacking(values,HordeUiTokens.SLATE),HordeUiTokens.PARCHMENT,false);
            if(button==swing || button==parry)CombatActionControl.preview(button,button==swing);
            button.measure(View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED),
                    View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED));
            button.setLayoutParams(new LinearLayout.LayoutParams(Math.max(nominal.width,button.getMeasuredWidth()),
                    Math.max(nominal.height,button.getMeasuredHeight())));
        }
        final LinearLayout contextRow=new LinearLayout(this);
        contextRow.setGravity(Gravity.END);
        contextRow.addView(interact);
        preview.addView(contextRow,matchWrap());
        addInterfacePreviewPair(preview,light,dodge,available);
        addInterfacePreviewPair(preview,parry,swing,available);
    }

    private void addInterfacePreviewPair(LinearLayout preview,Button first,Button second,int available) {
        final int gap=dp(12);
        final LinearLayout row=new LinearLayout(this);
        final boolean fits=first.getLayoutParams().width+second.getLayoutParams().width+gap<=available;
        row.setOrientation(fits?LinearLayout.HORIZONTAL:LinearLayout.VERTICAL);
        row.setGravity(Gravity.END);
        final LinearLayout.LayoutParams secondParams=(LinearLayout.LayoutParams)second.getLayoutParams();
        if(fits) secondParams.setMarginStart(gap); else secondParams.topMargin=gap;
        second.setLayoutParams(secondParams);
        row.addView(first); row.addView(second);
        final LinearLayout.LayoutParams rowParams=matchWrap();
        if(preview.getChildCount()>0) rowParams.topMargin=gap;
        preview.addView(row,rowParams);
    }

    private int interfaceBacking(InterfacePreferences.Values v,int color) {
        int alpha=Math.round((v.strongerBacking?95:v.opacity)*255/100f);
        return (alpha<<24)|(color&0x00ffffff);
    }

    private void applyInterfacePresentation() {
        if(preferences==null || attackButton==null || parryButton==null || interactButton==null || toggleHeldLightPoseButton==null) return;
        final InterfacePreferences.Values v=InterfacePreferences.read(preferences);
        final View root=findViewById(R.id.root);
        final android.graphics.Rect safe=HudSafeArea.read(root);
        final int safeLeft=safe.left,safeRight=safe.right,safeTop=safe.top,safeBottom=safe.bottom;
        final int width=root!=null && root.getWidth()>0?root.getWidth():getResources().getDisplayMetrics().widthPixels;
        final int height=root!=null && root.getHeight()>0?root.getHeight():getResources().getDisplayMetrics().heightPixels;
        if(BuildConfig.DEBUG && root!=null) {
            int[] position=new int[2];root.getLocationOnScreen(position);
            String witness="parent="+position[0]+","+position[1]+","+width+","+root.getHeight()+" insets="+safe;
            if(!witness.equals(lastHudLayoutWitness)) {
                Log.i("HordeHudLayout",witness);lastHudLayoutWitness=witness;
            }
        }
        if(controllerPrompt!=null) {
            FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)controllerPrompt.getLayoutParams();
            p.leftMargin=dp(16)+safeLeft; p.rightMargin=dp(16)+safeRight; p.bottomMargin=dp(16)+safeBottom;
            controllerPrompt.setLayoutParams(p);
            controllerPrompt.setMaxWidth(Math.max(dp(48),width-safeLeft-safeRight-dp(32)));
            controllerPrompt.setMaxLines(Integer.MAX_VALUE);
            controllerPrompt.setBackground(HordeUiTokens.plate(this,interfaceBacking(v,HordeUiTokens.CHARCOAL),HordeUiTokens.IRON,1));
        }
        UiControlLayout.apply(this,v,attackButton,parryButton,dodgeButton,interactButton,toggleHeldLightPoseButton,
                safeRight,safeBottom,width,Math.max(1,height-safeTop));
        styleGameplayActionButton(attackButton,interfaceBacking(v,HordeUiTokens.CHARCOAL),HordeUiTokens.PARCHMENT,false);
        for(Button b:new Button[]{parryButton,dodgeButton,interactButton})
            if(b!=null) styleGameplayActionButton(b,interfaceBacking(v,HordeUiTokens.SLATE),HordeUiTokens.PARCHMENT,false);
        styleGameplayActionButton(toggleHeldLightPoseButton,interfaceBacking(v,HordeUiTokens.SLATE),HordeUiTokens.PARCHMENT,true);
        if(menuButton!=null) {
            styleGameplayActionButton(menuButton,interfaceBacking(v,HordeUiTokens.SLATE),HordeUiTokens.PARCHMENT,true);
            PauseControl.apply(menuButton,safeRight,safeTop);
        }
        if(vitalityStatus!=null) {
            FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)vitalityStatus.getLayoutParams();
            p.gravity=Gravity.TOP|Gravity.START; p.setMarginStart(dp(16)+safeLeft); p.topMargin=dp(16)+safeTop;
            p.height=FrameLayout.LayoutParams.WRAP_CONTENT; vitalityStatus.setLayoutParams(p);
            vitalityStatus.setPadding(dp(10),dp(8),dp(10),dp(8)); vitalityStatus.setTextSize(12);
            vitalityStatus.setMaxWidth(Math.max(dp(42),width-safeLeft-safeRight-dp(128)));
            updateVitalityHud(lastPlayerVitality, lastPlayerMaxVitality, lastPlayerHalfHeart);
            vitalityStatus.setBackground(HordeUiTokens.plate(this,interfaceBacking(v,HordeUiTokens.CHARCOAL),HordeUiTokens.IRON,1));
        }
        layoutHealingFlaskHud();
        layoutKitCompassHud();
    }

    private void createKitCompassHud() {
        kitCompassView = new KitCompassView(this);
        kitCompassView.setVisibility(View.GONE);
        appRoot.addView(kitCompassView, new FrameLayout.LayoutParams(dp(64), dp(64),
                Gravity.TOP | Gravity.END));
        kitCompassNotice = new TextView(this);
        kitCompassNotice.setText(R.string.kit_compass_handoff);
        kitCompassNotice.setTextColor(0xFFF2E9D8);
        kitCompassNotice.setTextSize(15);
        kitCompassNotice.setTypeface(Typeface.create("serif", Typeface.BOLD));
        kitCompassNotice.setGravity(Gravity.CENTER);
        kitCompassNotice.setPadding(dp(12), dp(6), dp(12), dp(6));
        kitCompassNotice.setBackground(HordeUiTokens.plate(this, 0xD91A1713, HordeUiTokens.IRON, 1));
        kitCompassNotice.setClickable(false);
        kitCompassNotice.setFocusable(false);
        kitCompassNotice.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        kitCompassNotice.setVisibility(View.GONE);
        appRoot.addView(kitCompassNotice, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL));
        layoutKitCompassHud();
    }

    private void layoutKitCompassHud() {
        if (kitCompassView == null || kitCompassNotice == null || appRoot == null) return;
        final android.graphics.Rect safe = HudSafeArea.read(appRoot);
        final FrameLayout.LayoutParams compass = (FrameLayout.LayoutParams) kitCompassView.getLayoutParams();
        compass.topMargin = dp(124) + safe.top;
        compass.setMarginEnd(dp(16) + safe.right);
        kitCompassView.setLayoutParams(compass);
        final FrameLayout.LayoutParams notice = (FrameLayout.LayoutParams) kitCompassNotice.getLayoutParams();
        notice.bottomMargin = dp(112) + safe.bottom;
        notice.setMarginStart(dp(16) + safe.left);
        notice.setMarginEnd(dp(16) + safe.right);
        kitCompassNotice.setLayoutParams(notice);
    }

    private void updateKitCompassHud(int surfaceState) {
        if (kitCompassView == null || kitCompassNotice == null) return;
        final KitCompassHudState state;
        try { state = KitCompassHudState.decode(ProbeBridge.getKitCompassState()); }
        catch (RuntimeException | LinkageError unavailable) { hideKitCompassHud(); return; }
        final boolean blocked = !resumed || !surfaceStarted || surfaceState != 1 ||
                menuVisible || campaignMenuVisible || diagnosticsVisible || graphicsVisible ||
                rtLabVisible || benchmarkRunning || playtestReportVisible || deathOverlayVisible ||
                endingOverlayVisible || debugMotionActive || debugCaptureUiSuppressed;
        final boolean visible = KitCompassHudState.visible(state,
                preferences.getBoolean("show_hud", true), !blocked,
                lastPlayerLifePhase == PLAYER_ALIVE);
        kitCompassView.setVisibility(visible ? View.VISIBLE : View.GONE);
        if (visible) kitCompassView.setFrame(state.frame);
        final boolean dialogueVisible = chapterSubtitlePanel != null &&
                chapterSubtitlePanel.getVisibility() == View.VISIBLE;
        kitCompassNotice.setVisibility(visible && state.notice && !dialogueVisible ?
                View.VISIBLE : View.GONE);
    }

    private void hideKitCompassHud() {
        if (kitCompassView != null) kitCompassView.setVisibility(View.GONE);
        if (kitCompassNotice != null) kitCompassNotice.setVisibility(View.GONE);
    }

    private void layoutHealingFlaskHud() {
        if(flaskPanel==null || preferences==null)return;
        final View root=findViewById(R.id.root);
        final android.graphics.Rect safe=HudSafeArea.read(root);
        final int width=root!=null && root.getWidth()>0?root.getWidth():getResources().getDisplayMetrics().widthPixels;
        final InterfacePreferences.Values values=InterfacePreferences.read(preferences);
        FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)flaskPanel.getLayoutParams();
        final int vitalityHeight=vitalityStatus!=null && vitalityStatus.getHeight()>0?vitalityStatus.getHeight():dp(44);
        final int top=dp(24)+safe.top+vitalityHeight,start=dp(16)+safe.left;
        final int plateWidth=Math.max(dp(80),Math.min(dp(168),width/2-safe.left-dp(24)));
        final int backing=interfaceBacking(values,HordeUiTokens.SLATE);
        if(flaskLayoutWidth==plateWidth && flaskLayoutTop==top && flaskLayoutStart==start && flaskLayoutBacking==backing)return;
        flaskLayoutWidth=plateWidth;flaskLayoutTop=top;flaskLayoutStart=start;flaskLayoutBacking=backing;
        p.gravity=Gravity.TOP|Gravity.START;p.setMarginStart(start);p.topMargin=top;p.width=plateWidth;
        p.height=FrameLayout.LayoutParams.WRAP_CONTENT;flaskPanel.setLayoutParams(p);
        // Only the touch target has a backing; the gauge/count never becomes a prose plate.
        flaskPanel.setPadding(0,0,0,0);flaskPanel.setBackground(null);
        flaskTouchActions.setOrientation(LinearLayout.HORIZONTAL);
        drinkFlaskButton.setLayoutParams(new LinearLayout.LayoutParams(dp(56),dp(56)));
        restButton.setLayoutParams(new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,ViewGroup.LayoutParams.WRAP_CONTENT));
        restButton.setMinHeight(dp(48));restButton.setMinWidth(dp(48));restButton.setAllCaps(false);
        for(Button b:new Button[]{drinkFlaskButton,restButton})
            styleGameplayActionButton(b,backing,HordeUiTokens.PARCHMENT,false);
    }

    private void layoutRtStatus(boolean compact) {
        if(rtStatus==null) return;
        FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)rtStatus.getLayoutParams();
        int gravity=compact?Gravity.TOP|Gravity.END:Gravity.TOP|Gravity.CENTER_HORIZONTAL;
        android.graphics.Rect safe=HudSafeArea.read(findViewById(R.id.root));
        int top=dp(compact?64:16)+safe.top,right=compact?dp(16)+safe.right:0;
        if(p.gravity!=gravity || p.height!=(compact?dp(48):-2) || p.topMargin!=top || p.getMarginEnd()!=right) {
            p.gravity=gravity; p.height=compact?dp(48):-2; p.width=-2;
            p.topMargin=top; p.setMarginEnd(right); rtStatus.setLayoutParams(p);
        }
        rtStatus.setMinWidth(dp(compact?48:260)); rtStatus.setMaxWidth(dp(compact?80:360));
        rtStatus.setTextSize(compact?12:13);
    }

    private void requestGraphicsRevert(boolean close) {
        cancelGraphicsSave();
        dismissGraphicsPreviewDetails();
        if (close) graphicsPreviewImageOnly = false;
        graphicsLiveChoiceError = null;
        if (graphicsPreviewWanted) { graphicsDraft = graphicsConfirmed; resetGraphicsPreviewTimeline(); }
        if (close) graphicsRestoreDraftAfterPreview = null;
        if (graphicsPreviewWanted && close) {
            graphicsPreviewWanted = false;
            graphicsSceneRestoring = true;
            publishGraphicsPreview(false);
        }
        graphicsCloseAfterRevert = close;
        graphicsAwaitingRestore = true;
        graphicsBusy = true;
        setGraphicsEditorsEnabled(graphicsPanel, false);
        graphicsRequestSerial = requestTimedGraphicsRevert();
        graphicsConfirmationStarted = 0;
        if (graphicsRequestSerial == 0) {
            graphicsRequestSerial = setNativeGraphics(graphicsConfirmed);
            graphicsRecovering = true;
            if (close) { graphicsVisible = false; showSettings(); }
        }
    }

    private void updateGraphicsActionButtons(boolean draftApplyReady, int state,
            boolean busy, boolean ready, boolean previewReady) {
        graphicsApply.setEnabled(!graphicsAwaitingRestore && !graphicsSceneRestoring && graphicsSaveSerial == 0 &&
                !busy && (graphicsPreviewWanted ? previewReady && graphicsLiveChoiceError == null && state != 2 : draftApplyReady));
    }

    private void addGraphicsSelectionSummary(LinearLayout panel) {
        graphicsSelectionSummary=new TextView(this);
        graphicsSelectionSummary.setTextColor(HordeUiTokens.BRASS); graphicsSelectionSummary.setTextSize(14);
        // Let both values reflow at accessibility fonts; never ellipsize the Saved value.
        panel.addView(graphicsSelectionSummary,matchWrap());
        updateGraphicsSelectionSummary(false);
    }

    private String graphicsSelectionSummaryText(boolean currentPresented) {
        final String selected=graphicsDraft==null?"unavailable":GraphicsPreviewOptions.resolutionLabel(graphicsDraft.scale);
        final String saved=graphicsConfirmed==null?"unavailable":GraphicsPreviewOptions.resolutionLabel(graphicsConfirmed.scale);
        return (graphicsPreviewWanted?(currentPresented?"Preview ":"Requested "):"Draft ") + selected + " / Saved " + saved;
    }

    private void updateGraphicsSelectionSummary(boolean currentPresented) {
        if (graphicsSelectionSummary==null || graphicsPreviewModalOpen()) return;
        final String text=graphicsSelectionSummaryText(currentPresented);
        if (!text.contentEquals(graphicsSelectionSummary.getText())) graphicsSelectionSummary.setText(text);
    }

    private int expectedGraphicsReturnProfile() {
        return entryMenuEnabled ? EntryMenuState.PROFILE_ENTRY : EntryMenuState.PROFILE_SHOWCASE;
    }

    private final Runnable refreshGraphics = new Runnable() {
        @Override public void run() {
            if (!graphicsVisible && !graphicsRecovering && !graphicsSceneRestoring) return;
            if (!resumed) return;
            final long now = SystemClock.elapsedRealtime();
            final long pollNs = SystemClock.elapsedRealtimeNanos();
            if (graphicsLatencySerial != 0) {
                ++graphicsLatencyPollCount;
                if (graphicsLatencyPollDueNs != 0) graphicsLatencyMaxPollLatenessNs = Math.max(
                        graphicsLatencyMaxPollLatenessNs, Math.max(0, pollNs - graphicsLatencyPollDueNs));
            }
            final double seconds = graphicsPollTime == 0 ? 0 : Math.max(0, now - graphicsPollTime) / 1000.0;
            graphicsPollTime = now;
            if (graphicsSaveGeneration != surfaceRequestGeneration) cancelGraphicsSave();
            final long[] a = ProbeBridge.getGraphicsSnapshot();
            if (a == null || a.length != 28) { scheduleGraphicsPoll(this); return; }
            final boolean presented = GraphicsPreferences.presented(a, surfaceRequestGeneration);
            if (graphicsRecovering && presented && (a[14] & 64) == 0 &&
                    GraphicsPreferences.matchesEffective(a, graphicsConfirmed) &&
                    GraphicsPreferences.matchesRequested(a, graphicsConfirmed) &&
                    (!graphicsAwaitingRestore || (graphicsRequestSerial > 0 && a[0] == graphicsRequestSerial))) {
                if (GraphicsPreferences.clearAfterRestore(preferences)) {
                    if (graphicsAwaitingRestore) {
                        // The direct fallback bypassed the edit session's pending Revert. Rebase
                        // only after this exact restored RT receipt, so editing can resume safely.
                        ProbeBridge.beginGraphicsEdit(graphicsConfirmed.scale, graphicsConfirmed.water,
                                graphicsConfirmed.fire, graphicsConfirmed.cap, graphicsConfirmed.glassEnabled,
                                graphicsConfirmed.shadow, graphicsConfirmed.mistEnabled, graphicsConfirmed.dust);
                    }
                    graphicsRecovering = false;
                    Toast.makeText(MainActivity.this, R.string.graphics_restored, Toast.LENGTH_LONG).show();
                }
            }
            final int restoredProfile = expectedGraphicsReturnProfile();
            if (graphicsSceneRestoring && presented && a[19] == restoredProfile) graphicsSceneRestoring = false;
            if (graphicsVisible) {
                final int state = (int)a[2];
                if (state == 5 || ((a[14] & 64) != 0 && a[0] == graphicsSaveSerial &&
                        a[1] == graphicsSaveGeneration)) cancelGraphicsSave();
                final boolean busy = state == 1 || state == 2 || state == 4;
                graphicsBusy = busy;
                setGraphicsEditorsEnabled(graphicsPanel, !busy);
                if (graphicsDetailsPanel != null) setGraphicsEditorsEnabled(graphicsDetailsPanel, !busy);
                final GraphicsPreferences.Values expected = graphicsAwaitingRestore ? graphicsConfirmed :
                        graphicsSubmitted != null ? graphicsSubmitted : graphicsConfirmed;
                final boolean ready = presented && a[0] == graphicsRequestSerial &&
                        GraphicsPreferences.matchesEffective(a, expected) && GraphicsPreferences.matchesRequested(a, expected) &&
                        (!graphicsPreviewWanted || GraphicsPreviewOptions.presented(a,
                                surfaceRequestGeneration, graphicsRequestSerial, expected));
                if (ready && graphicsLatencySerial == a[0]) {
                    Log.i("HordeGraphicsLatency", "UI_ACK_SEEN serial=" + a[0] +
                            " generation=" + surfaceRequestGeneration + " state=" + state +
                            " profile=" + a[19] + " observed_elapsed_ns=" + pollNs +
                            " request_to_observation_wall_ms=" + (pollNs - graphicsLatencyRequestNs) / 1.0e6 +
                            " polls=" + graphicsLatencyPollCount + " max_poll_lateness_ms=" +
                            graphicsLatencyMaxPollLatenessNs / 1.0e6);
                    graphicsLatencySerial = 0; // One observation per accepted UI request.
                }
                if (state == 2 && ready && graphicsSaveSerial == graphicsRequestSerial && graphicsSaveSerial != 0) {
                    confirmGraphicsSelection();
                    scheduleGraphicsPoll(this);
                    return; // Await the native post-confirm/restore state before enabling editors.
                }
                if (state == 2 && ready) {
                    final boolean firstConfirmationPoll = graphicsConfirmationStarted == 0;
                    if (firstConfirmationPoll) graphicsConfirmationStarted = now;
                    final long reverted = ProbeBridge.advanceGraphicsConfirmation(firstConfirmationPoll ? 0 : seconds,
                            true, surfaceRequestGeneration);
                    if (reverted != 0) { graphicsRequestSerial = reverted; graphicsConfirmationStarted = 0;
                        if (graphicsPreviewWanted) { graphicsDraft = graphicsConfirmed; resetGraphicsPreviewTimeline(); }
                        graphicsAwaitingRestore = true; }
                }
                if (graphicsSceneRestoring && ready && a[19] == 1 && (a[14] & 64) != 0) {
                    graphicsSceneRestoring = false; graphicsPreviewWanted = true; graphicsCloseAfterRevert = false;
                    graphicsRecoveryNotice = "The game scene could not be restored. The previous preview is available; try Return to Graphics again.";
                    showGraphicsPage();
                }
                if (graphicsSceneRestoring && presented && a[19] == restoredProfile) graphicsSceneRestoring = false;
                if (state == 0 && ready && graphicsAwaitingRestore && !graphicsSceneRestoring) {
                    graphicsAwaitingRestore = false;
                    GraphicsPreferences.clearAfterRestore(preferences);
                    graphicsDraft = graphicsRestoreDraftAfterPreview != null ? graphicsRestoreDraftAfterPreview : graphicsConfirmed;
                    graphicsRestoreDraftAfterPreview = null;
                    if (graphicsCloseAfterRevert && a[19] == restoredProfile) {
                        graphicsVisible = false; handler.removeCallbacks(this); showSettings(); return;
                    }
                    showGraphicsPage();
                }
                final boolean previewReady = graphicsPreviewWanted && GraphicsPreviewOptions.presented(a,
                        surfaceRequestGeneration, graphicsRequestSerial, previewSelection());
                final boolean draftApplyReady = !busy &&
                        ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) == 1;
                updateGraphicsActionButtons(draftApplyReady, state, busy, ready, previewReady);
                updateGraphicsSelectionSummary(previewReady);
                if (graphicsPreviewWanted) {
                    for (int choice = 0; choice < graphicsOptionButtons.length; ++choice) {
                        final Button option = graphicsOptionButtons[choice];
                        if (option != null) {
                            final String label = graphicsOptionLabel(choice);
                            if (!label.contentEquals(option.getText())) option.setText(label);
                            option.setContentDescription(label + "; choose live preview setting");
                            option.setEnabled(!busy && previewReady && graphicsLiveChoiceError == null);
                        }
                    }
                    graphicsPreviewViewport.restorePendingFocus(menuScrim);
                }
                graphicsRevert.setEnabled(state != 4);
                final String preset = graphicsDraft.same(GraphicsPreferences.baseline()) ?
                        "Accepted 1.6.1 baseline" : graphicsDraft.same(GraphicsPreferences.mobileDefaults()) ? "Mobile defaults" : "Custom";
                final String status = state == 1 ? "Waiting for RT frame · Saved unchanged" : state == 4 ? "Restoring saved settings" :
                        state == 5 ? "Trial failed · previous output retained" : state == 2 ?
                        (ready ? "Waiting to save or restore settings" :
                        "Waiting for current RT frame · Saved unchanged") :
                        state == 3 && graphicsConfirmed != null && graphicsDraft.same(graphicsConfirmed) ? "Confirmed and saved" :
                        graphicsConfirmed != null && graphicsDraft.same(graphicsConfirmed) ? "Saved settings selected" :
                        "Not saved · choose Apply";
                final String settingsText = preset + "\n" + status + "\nRequested: " + graphicsDraft.scale + "% / water " +
                        waterName(graphicsDraft.water) + " / fire " + GraphicsPreviewOptions.fireLabel(graphicsDraft.fire) +
                        " / glass " + (graphicsDraft.glassEnabled ? "On" : "Off") +
                        " / shadows " + GraphicsPreviewOptions.shadowLabel(graphicsDraft.shadow) + " / mist " + (graphicsDraft.mistEnabled ? "On" : "Off") +
                        " / particles " + GraphicsPreviewOptions.dustLabel(graphicsDraft.dust) +
                        (presented ? " / planned " + ((a[9] * graphicsDraft.scale + 50) / 100) + " x " +
                        ((a[10] * graphicsDraft.scale + 50) / 100) : " / planned extent unavailable") +
                        "\nSaved: " + (graphicsConfirmed == null ? "unavailable" : graphicsConfirmed.scale + "% / water " + waterName(graphicsConfirmed.water) +
                        " / fire " + GraphicsPreviewOptions.fireLabel(graphicsConfirmed.fire) + " / glass " + (graphicsConfirmed.glassEnabled ? "On" : "Off") +
                        " / shadows " + GraphicsPreviewOptions.shadowLabel(graphicsConfirmed.shadow) + " / mist " + (graphicsConfirmed.mistEnabled ? "On" : "Off") +
                        " / particles " + GraphicsPreviewOptions.dustLabel(graphicsConfirmed.dust) +
                        " / cap " + graphicsConfirmed.cap + " Hz") +
                        "\nEffective: " + (presented ? a[3] + "% / " + a[7] + " x " + a[8] + " internal / " +
                        a[9] + " x " + a[10] + " output / water " + waterName((int)a[4]) + " / fire " +
                        GraphicsPreviewOptions.fireLabel((int)a[5]) + " / glass " + (a[20] == 1 ? "On" : "Off") +
                        " / shadows " + GraphicsPreviewOptions.shadowLabel((int)a[22]) + " / mist " + (a[24] == 1 ? "On" : "Off") +
                        " / particles " + GraphicsPreviewOptions.dustLabel((int)a[26]) : "not yet presented") + "\n" +
                        (presented ? (a[11] == 1 ? getString(R.string.graphics_optics_high) : getString(R.string.graphics_optics_mobile)) :
                        "Optical profile: unavailable until an RT frame presents.") + "\nBackend: " +
                        (presented ? (a[12] == 2 ? "RayQueryCompute" : "RayTracingPipeline") : "not yet presented");
                graphicsDetailedStatus = settingsText;
                if (graphicsPreviewWanted) refreshGraphicsPreviewTelemetry(a, settingsText);
                else {
                    if (!status.contentEquals(graphicsTelemetry.getText())) graphicsTelemetry.setText(status);
                    updateGraphicsTelemetryAccessibilityDetails(settingsText);
                }
            }
            scheduleGraphicsPoll(this);
        }
    };

    private int musicVolumePercent() {
        return Math.max(0, Math.min(100, preferences.getInt(PREF_MUSIC_VOLUME, 70)));
    }

    private void updateReadyRtLabel() {
        // Benchmark progress/return handling owns this shared label for its
        // entire lifetime. The periodic generic RT poll must not flash over it.
        if (benchmarkRunning) return;
        layoutRtStatus(true);
        rtStatus.setText(R.string.rt_active_compact);
        rtStatus.setContentDescription(getString(R.string.rt_active)+"; opens diagnostics");
    }

    private void toggleBenchmarkProgressDetails() {
        if(!benchmarkRunning && !openingBenchmarkPending())return;
        benchmarkStatusExpanded=!benchmarkStatusExpanded;
        updateBenchmarkProgress(benchmarkProgressLabel,benchmarkProgressRaw);
    }

    private void updateBenchmarkProgress(String label,String progress) {
        if(rtStatus==null)return;
        benchmarkProgressLabel=label;benchmarkProgressRaw=progress;
        final boolean returning=openingBenchmarkBlocked || openingBenchmarkCancelRequested;
        final int hint=returning?(benchmarkStatusExpanded?R.string.benchmark_progress_hide_only:R.string.benchmark_progress_details_only):
            benchmarkStatusExpanded?R.string.benchmark_progress_hide:R.string.benchmark_progress_details;
        final String visible=label+"\n"+(benchmarkStatusExpanded?progress:BenchmarkProgressText.compact(progress))+"\n"+getString(hint);
        if(!android.text.TextUtils.equals(rtStatus.getText(),visible))rtStatus.setText(visible);
        rtStatus.setContentDescription(label+". "+progress+". "+getString(hint));
        setBenchmarkStatusExpanded(benchmarkStatusExpanded);
    }

    private void setBenchmarkStatusExpanded(boolean expanded) {
        if (rtStatus == null) return;
        benchmarkStatusExpanded = expanded;
        if(benchmarkRunning || openingBenchmarkPending()) {
            android.graphics.Rect safe=HudSafeArea.read(findViewById(R.id.root));
            FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)rtStatus.getLayoutParams();
            p.gravity=Gravity.TOP|Gravity.CENTER_HORIZONTAL;p.width=ViewGroup.LayoutParams.MATCH_PARENT;
            p.height=ViewGroup.LayoutParams.WRAP_CONTENT;p.topMargin=safe.top+dp(16);
            p.leftMargin=safe.left+dp(16);p.rightMargin=safe.right+dp(16);p.setMarginEnd(p.rightMargin);
            rtStatus.setLayoutParams(p);rtStatus.setMinWidth(0);rtStatus.setMaxWidth(Integer.MAX_VALUE);
            rtStatus.setMaxLines(Integer.MAX_VALUE);rtStatus.setTextSize(13);
        } else {
            layoutRtStatus(false);rtStatus.setMaxLines(1);
            FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)rtStatus.getLayoutParams();
            p.height=dp(40);p.leftMargin=p.rightMargin=0;rtStatus.setLayoutParams(p);
        }
    }

    private void setGameplayPaused(boolean paused) {
        if(openingBenchmarkRecoveryRejected)return;
        if (paused) {stopChapterAmbience();stopPrivateLichRevivalAudio();}
        if(!paused && (campaignMenuVisible || (campaignState!=null && campaignState.loadBarrier()))) paused=true;
        if (paused) {
            hideKitCompassHud();
            stopKitAnkleFoley();
            clearRunIntent();
            clearCrouchIntent();
        }
        if (paused) suspendAndResetWaterfall(); // Same generation retains the Core cursor.
        if (musicPlayback != null) musicPlayback.setSuspended(paused || !resumed ||
                !surfaceStarted || ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1);
        ProbeBridge.setSimulationPaused(paused); // Existing JNI mailbox authority unchanged.
    }

    private void clearRunIntent() {
        runToggleEnabled = false;
        if (runButton != null) runButton.setText(R.string.run);
        try { ProbeBridge.clearRunIntent(); }
        catch (RuntimeException | LinkageError ignored) { /* Lifecycle cleanup is best effort. */ }
    }

    private void clearCrouchIntent() {
        clearCrouchIntent(false);
    }

    private void clearCrouchIntent(boolean preserveFreshControllerHold) {
        crouchBlockedControlKeys |= crouchControlKeys;
        crouchControlKeys = 0;
        if (!preserveFreshControllerHold) controllerInput.clearCrouchHold();
        if (crouchButton != null) { crouchButton.setText(R.string.crouch); crouchButton.setContentDescription(getString(R.string.crouch)); }
        if (preserveFreshControllerHold) return; // A fresh hold adds to the explicit touch-toggle intent.
        try { ProbeBridge.clearCrouchIntent(); }
        catch (RuntimeException | LinkageError ignored) { /* Lifecycle cleanup is best effort. */ }
    }

    private void showDiagnostics(final boolean errorState) {
        invalidateLookoutObjective();
        menuVisible = true;
        diagnosticsVisible = true;
        diagnosticsErrorState = errorState;
        diagnosticsRefreshTick = 0;
        setGameplayPaused(true);
        clearTouchState();
        menuScrim.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        refreshDiagnosticsText();
        diagnosticsPanel.setVisibility(View.VISIBLE);
        diagnosticsPanel.bringToFront();
    }

    private void refreshDiagnosticsText() {
        String currentReport = reportText;
        try {
            currentReport = ProbeBridge.getTextReport()
                    + "\nReport directory: " + getFilesDir().getAbsolutePath() + "/" + REPORT_DIRECTORY
                    + "\nReport files: " + TEXT_REPORT_FILE + ", " + JSON_REPORT_FILE;
        } catch (final Throwable ignored) {
            // Retain the last readable report if the native bridge is unavailable.
        }
        reportTextView.setText((diagnosticsErrorState ? getString(R.string.rt_error) + "\n\n" : "") + currentReport);
    }

    private void resetRoute() {
        clearRunIntent();
        stopChapterAmbience();
        stopKitAnkleFoley();
        ++delayedGameplayFeedbackGeneration;
        stopPrivateLichRevivalAudio();
        clearVerticalProofFeedbackSelection();
        suspendAndResetWaterfall();
        endingOverlayVisible = false;
        endingOverlayDismissed = false;
        rtLabNewlyUnlocked = false;
        for (int i = 0; i < viewControls.length; ++i) viewControls[i] = 0.0f;
        viewControls[2] = 1.8f;
        activePointers[0] = -1;
        activePointers[1] = -1;
        restoreAuthoredRtLabTuning();
        ProbeBridge.requestRouteReset();
        pushViewControls();
    }

    private void updateVitalityHud(final int vitality, final int maximum) {
        updateVitalityHud(vitality, maximum, false);
    }
    private void updateVitalityHud(final int vitality, final int maximum, final boolean halfHeart) {
        if (vitality <= 0) clearRunIntent();
        final int safeMaximum = Math.max(0, maximum);
        final int safeVitality = Math.max(0, Math.min(safeMaximum, vitality));
        lastPlayerVitality = safeVitality;
        lastPlayerMaxVitality = safeMaximum;
        lastPlayerHalfHeart = halfHeart && safeVitality > 0;
        final int available = Math.max(dp(22), Math.min(vitalityStatus.getMaxWidth()
                - vitalityStatus.getPaddingLeft() - vitalityStatus.getPaddingRight(),
                getResources().getDisplayMetrics().widthPixels - dp(148)));
        vitalityStatus.setText("");
        vitalityStatus.setCompoundDrawables(new VitalityHeartsDrawable(this, safeVitality, safeMaximum, available, lastPlayerHalfHeart),
                null, null, null);
        vitalityStatus.setCompoundDrawablePadding(0);
        vitalityStatus.setContentDescription(lastPlayerHalfHeart
                ? getString(R.string.vitality_half_accessibility, safeVitality - 1, safeMaximum)
                : getString(R.string.vitality_accessibility, safeVitality, safeMaximum));
    }

    private void showDeathOverlay() {
        if (entryMenuEnabled || deathOverlayVisible || graphicsVisible || playtestReportVisible || benchmarkRunning || debugCaptureUiSuppressed) return;
        renderDeathOverlay();
    }

    private void renderDeathOverlay() {
        invalidateLookoutObjective();
        deathOverlayVisible = true;
        menuVisible = true;
        setGameplayPaused(true);
        clearTouchState();
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        diagnosticsPanel.setVisibility(View.GONE);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();

        final LinearLayout panel = createPanel(getString(R.string.you_fell), getString(R.string.death_message));
        if(campaignDeathMessage!=null) addBody(panel,campaignDeathMessage);
        addMenuButton(panel,"Load checkpoint",() -> showCampaignMenu(CampaignMenuState.LOAD));
        addMenuButtonRow(panel,
                getString(R.string.retry_encounter), this::retryEncounter,
                getString(R.string.restart_route), this::restartAfterDeath);
        addMenuButton(panel, getString(R.string.quit_to_main_menu), this::returnGameplayToMainMenu);
        attachPanel(panel);
    }

    private void showEndingOverlay() {
        if (entryMenuEnabled || endingOverlayVisible || endingOverlayDismissed || deathOverlayVisible ||
                menuVisible || graphicsVisible || playtestReportVisible || rtLabVisible || benchmarkRunning || debugCaptureUiSuppressed) return;
        endingOverlayVisible = true;
        menuVisible = true;
        setGameplayPaused(true);
        clearTouchState();
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        diagnosticsPanel.setVisibility(View.GONE);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();

        final boolean labAvailable = rtLabUnlocked || debugRtLabAccess;
        final LinearLayout panel = createPanel(
                rtLabNewlyUnlocked ? getString(R.string.rt_lab_unlocked) : getString(R.string.ending_title),
                rtLabNewlyUnlocked ? getString(R.string.rt_lab_unlocked_subtitle) : getString(R.string.ending_subtitle));
        addBody(panel, getString(R.string.ending_body));
        if (labAvailable) {
            addMenuButton(panel, getString(R.string.open_rt_lab), () -> openRtLab(true));
        }
        addMenuButtonRow(panel,
                getString(R.string.continue_label), this::continueAfterEnding,
                getString(R.string.begin_again), this::restartAfterEnding);
        addMenuButton(panel, getString(R.string.quit_to_main_menu), this::returnGameplayToMainMenu);
        attachPanel(panel);
    }

    private boolean persistRtLabUnlockIfEligible() {
        if (rtLabUnlocked || !ProbeBridge.isRtLabUnlockEligible()) return false;
        rtLabUnlocked = true;
        rtLabNewlyUnlocked = true;
        preferences.edit().putBoolean(PREF_RT_LAB_UNLOCKED, true).apply();
        return true;
    }

    private void openRtLab(final boolean returnToEnding) {
        rtLabReturnToEnding = returnToEnding;
        if (returnToEnding) endingOverlayVisible = false;
        showRtLab();
    }

    private void showRtLab() {
        rtLabVisible = true;
        menuVisible = true;
        diagnosticsVisible = false;
        setGameplayPaused(true);
        clearTouchState();
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        diagnosticsPanel.setVisibility(View.GONE);
        menuScrim.setVisibility(View.VISIBLE);
        menuScrim.removeAllViews();

        final LinearLayout panel = createRtLabPanel();
        addBody(panel, getString(R.string.rt_lab_body));
        addRtLabSlider(panel, getString(R.string.rt_lab_waterfall_width),
                rtWaterfallWidthPercent, 25, 200, "%", value -> {
                    rtWaterfallWidthPercent = value;
                    publishRtSceneTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_roof_open),
                rtRoofOpenPercent, 0, 100, "%", value -> {
                    rtRoofOverrideEnabled = true;
                    rtRoofOpenPercent = value;
                    publishRtSceneTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_dawn_reveal),
                rtDawnRevealPercent, 0, 100, "%", value -> {
                    rtDawnOverrideEnabled = true;
                    rtDawnRevealPercent = value;
                    publishRtSceneTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_fog_density),
                rtFogDensityPercent, 0, 200, "%", value -> {
                    rtFogDensityPercent = value;
                    publishRtSceneTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_fire_strength),
                rtFireStrengthPercent, 0, 200, "%", value -> {
                    rtFireStrengthPercent = value;
                    publishRtFireTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_fire_turbulence),
                rtFireTurbulencePercent, 0, 200, "%", value -> {
                    rtFireTurbulencePercent = value;
                    publishRtFireTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_fire_smoke),
                rtFireSmokePercent, 0, 200, "%", value -> {
                    rtFireSmokePercent = value;
                    publishRtFireTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_glass_visibility),
                rtGlassVisibilityPercent, 0, 100, "%", value -> {
                    rtGlassVisibilityPercent = value;
                    publishRtGlassTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_glass_transmission),
                rtGlassTransmissionPercent, 0, 100, "%", value -> {
                    rtGlassTransmissionPercent = value;
                    publishRtGlassTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_glass_ior),
                rtGlassIorHundredths, 100, 250, "", value -> {
                    rtGlassIorHundredths = value;
                    publishRtGlassTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_glass_roughness),
                rtGlassRoughnessPercent, 0, 100, "%", value -> {
                    rtGlassRoughnessPercent = value;
                    publishRtGlassTuning();
                });

        addMenuButton(panel, getString(R.string.rt_lab_light_group, rtLightGroupName()), () -> {
            rtLightGroup = (rtLightGroup + 1) % rtLightHueDegrees.length;
            showRtLab();
        });
        addRtLabSlider(panel, getString(R.string.rt_lab_light_hue),
                rtLightHueDegrees[rtLightGroup], -180, 180, "°", value -> {
                    rtLightHueDegrees[rtLightGroup] = value;
                    publishRtLightTuning();
                });
        addRtLabSlider(panel, getString(R.string.rt_lab_light_intensity),
                rtLightIntensityPercent[rtLightGroup], 0, 200, "%", value -> {
                    rtLightIntensityPercent[rtLightGroup] = value;
                    publishRtLightTuning();
                });

        addWorkloadSelector(panel);

        rtLabTelemetry = new TextView(this);
        rtLabTelemetry.setTextColor(0xFFD8F0D0);
        rtLabTelemetry.setTextSize(11);
        rtLabTelemetry.setTypeface(Typeface.MONOSPACE);
        rtLabTelemetry.setMinHeight(dp(48));
        rtLabTelemetry.setGravity(Gravity.CENTER_VERTICAL);
        rtLabTelemetry.setPadding(0, dp(8), 0, dp(8));
        panel.addView(rtLabTelemetry, matchWrap());

        addMenuButtonRow(panel,
                getString(R.string.restore_authored), () -> {
                    restoreAuthoredRtLabTuning();
                    showRtLab();
                },
                getString(R.string.back), this::closeRtLab);
        attachPanel(panel);
        handler.removeCallbacks(refreshRtLabTelemetry);
        handler.post(refreshRtLabTelemetry);
    }

    private LinearLayout createRtLabPanel() {
        final LinearLayout panel = createPanel(getString(R.string.rt_lab), getString(R.string.rt_lab_eyebrow));
        final GradientDrawable background = new GradientDrawable();
        background.setColor(0xD9151719);
        background.setCornerRadius(dp(4));
        background.setStroke(dp(1), HordeUiTokens.BRASS);
        panel.setBackground(background);
        return panel;
    }

    private void addWorkloadSelector(final LinearLayout panel) {
        final TextView label = new TextView(this);
        label.setText(getString(R.string.rt_lab_workload));
        label.setTextColor(0xFFFFE5BA);
        label.setTextSize(15);
        label.setPadding(0, dp(8), 0, 0);
        panel.addView(label, matchWrap());

        final LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.VERTICAL);
        final String[] names = {getString(R.string.rt_lab_lean), getString(R.string.rt_lab_authored),
                getString(R.string.rt_lab_max)};
        for (int preset = 0; preset < names.length; ++preset) {
            final int selectedPreset = preset;
            final Button button = createMenuButton(
                    (rtWorkloadPreset == preset ? "● " : "") + names[preset], () -> {
                        rtWorkloadPreset = selectedPreset;
                        ProbeBridge.setRtWorkloadPreset(selectedPreset);
                        showRtLab();
                    });
            button.setSingleLine(true);
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                button.setAutoSizeTextTypeUniformWithConfiguration(
                        10, 15, 1, TypedValue.COMPLEX_UNIT_SP);
            } else {
                button.setTextSize(10);
            }
            final LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                    LinearLayout.LayoutParams.MATCH_PARENT, dp(48));
            if (preset > 0) params.topMargin = dp(6);
            row.addView(button, params);
        }
        final LinearLayout.LayoutParams rowParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        rowParams.topMargin = dp(6);
        panel.addView(row, rowParams);
    }

    private void closeRtLab() {
        rtLabVisible = false;
        rtLabTelemetry = null;
        handler.removeCallbacks(refreshRtLabTelemetry);
        if (rtLabReturnToEnding) {
            endingOverlayVisible = false;
            showEndingOverlay();
        } else {
            showMainMenu(false);
        }
    }

    private String rtLightGroupName() {
        switch (rtLightGroup) {
            case 1: return getString(R.string.rt_lab_skylight);
            case 2: return getString(R.string.rt_lab_passage);
            case 3: return getString(R.string.rt_lab_staff);
            default: return getString(R.string.rt_lab_torch);
        }
    }

    private void publishRtSceneTuning() {
        ProbeBridge.setRtSceneTuning(
                rtWaterfallWidthPercent / 100.0f,
                rtRoofOverrideEnabled, rtRoofOpenPercent / 100.0f,
                rtDawnOverrideEnabled, rtDawnRevealPercent / 100.0f,
                rtFogDensityPercent / 100.0f);
    }

    private void publishRtLightTuning() {
        ProbeBridge.setRtLightTuning(
                rtLightGroup,
                rtLightHueDegrees[rtLightGroup],
                rtLightIntensityPercent[rtLightGroup] / 100.0f);
    }

    static String installedUpdateVersion(final String packageVersion) {
        if (packageVersion == null) return "";
        return packageVersion.endsWith("-debug")
                ? packageVersion.substring(0, packageVersion.length() - "-debug".length())
                : packageVersion;
    }

    private String installedUpdateVersion() {
        try {
            return installedUpdateVersion(
                    getPackageManager().getPackageInfo(getPackageName(), 0).versionName);
        } catch (final Exception error) {
            Log.w(TAG, "Installed package version was unavailable for the update check.", error);
            return "";
        }
    }

    private void checkForUpdates(final boolean manualRequest) {
        if (manualRequest) {
            handler.removeCallbacks(runStartupUpdateCheck);
            startupUpdateCheckScheduled = false;
            startupUpdateCheckCompleted = true;
        }
        if (updateCheckInFlight) {
            if (manualRequest) {
                Toast.makeText(this, R.string.update_check_in_progress, Toast.LENGTH_SHORT).show();
            }
            return;
        }
        updateCheckInFlight = true;
        final String installedVersion = installedUpdateVersion();
        updateExecutor.execute(() -> {
            int statusCode = 0;
            byte[] body = new byte[0];
            HttpsURLConnection connection = null;
            try {
                final JSONObject request = new JSONObject(new String(
                        ProbeBridge.getGitHubReleaseRequestContract(), StandardCharsets.UTF_8));
                final URL endpoint = new URL(request.getString("url"));
                if (!"https".equalsIgnoreCase(endpoint.getProtocol())) {
                    throw new IllegalStateException("Native update request was not HTTPS.");
                }
                connection = (HttpsURLConnection) endpoint.openConnection();
                connection.setInstanceFollowRedirects(false);
                connection.setConnectTimeout(3500);
                connection.setReadTimeout(5000);
                connection.setRequestMethod("GET");
                connection.setRequestProperty("Accept", request.getString("accept"));
                connection.setRequestProperty("X-GitHub-Api-Version", request.getString("apiVersion"));
                connection.setRequestProperty("User-Agent", request.getString("userAgent"));
                statusCode = connection.getResponseCode();
                final InputStream response = statusCode >= 200 && statusCode < 300
                        ? connection.getInputStream() : connection.getErrorStream();
                body = readBoundedUpdateResponse(
                        response, request.getInt("maximumResponseBytes"));
            } catch (final Exception error) {
                Log.w(TAG, "GitHub Releases update check failed.", error);
            } finally {
                if (connection != null) connection.disconnect();
            }

            final String decision = new String(ProbeBridge.evaluateGitHubReleaseUpdate(
                    installedVersion, statusCode, body), StandardCharsets.UTF_8);
            runOnUiThread(() -> presentUpdateDecision(decision, manualRequest));
        });
    }

    private static byte[] readBoundedUpdateResponse(final InputStream response,
                                                     final int maximumBytes) throws Exception {
        if (response == null) return new byte[0];
        if (maximumBytes <= 0 || maximumBytes > 1024 * 1024) {
            throw new IllegalArgumentException("Native update response limit is invalid.");
        }
        try (InputStream input = response;
             ByteArrayOutputStream output = new ByteArrayOutputStream(8192)) {
            final byte[] buffer = new byte[8192];
            int total = 0;
            while (true) {
                final int read = input.read(buffer);
                if (read < 0) break;
                final int accepted = Math.min(read, maximumBytes + 1 - total);
                if (accepted > 0) output.write(buffer, 0, accepted);
                total += accepted;
                if (total > maximumBytes) break;
            }
            return output.toByteArray();
        }
    }

    private void presentUpdateDecision(final String decisionJson, final boolean manualRequest) {
        updateCheckInFlight = false;
        if (benchmarkAutomationId != null) return;
        if (isFinishing() || (Build.VERSION.SDK_INT >= 17 && isDestroyed())) return;
        if (!resumed) {
            pendingUpdateDecision = decisionJson;
            pendingUpdateManualRequest = manualRequest;
            return;
        }
        pendingUpdateDecision = null;
        try {
            final JSONObject decision = new JSONObject(decisionJson);
            final String status = decision.optString("status", "error");
            if ("update-available".equals(status)) {
                final JSONObject update = decision.optJSONObject("update");
                if (update == null || updatePromptShown) return;
                final String releaseUrl = update.optString("releasePageUrl", "");
                if (!releaseUrl.startsWith(GITHUB_RELEASE_PAGE_PREFIX)) return;
                updatePromptShown = true;
                final String version = update.optString("version", "new");
                final String title = update.optString("title", "");
                final String notes = update.optString("notes", "");
                final StringBuilder message = new StringBuilder(
                        getString(R.string.update_available_body, version));
                if (!title.isEmpty()) message.append("\n\n").append(title);
                if (!notes.isEmpty()) message.append("\n\n").append(notes);
                final AlertDialog updateDialog = new AlertDialog.Builder(this)
                        .setTitle(R.string.update_available_title)
                        .setMessage(message.toString())
                        .setPositiveButton(R.string.update_now, (dialog, which) ->
                                openVerifiedReleasePage(releaseUrl))
                        .setNegativeButton(R.string.later, null)
                        .show();
                installControllerDialog(updateDialog);
            } else if (manualRequest && "up-to-date".equals(status)) {
                Toast.makeText(this, R.string.up_to_date, Toast.LENGTH_LONG).show();
            } else if (manualRequest) {
                Toast.makeText(this, R.string.update_check_failed, Toast.LENGTH_LONG).show();
            }
        } catch (final Exception error) {
            Log.w(TAG, "Native update decision was invalid.", error);
            if (manualRequest) {
                Toast.makeText(this, R.string.update_check_failed, Toast.LENGTH_LONG).show();
            }
        }
    }

    private void scheduleStartupUpdateCheck() {
        if (benchmarkAutomationId != null || debugCaptureUiSuppressed || debugAutomationAutostart ||
                startupUpdateCheckCompleted || startupUpdateCheckScheduled) return;
        startupUpdateCheckScheduled = true;
        handler.postDelayed(runStartupUpdateCheck, 1500L);
    }

    private void openVerifiedReleasePage(final String releaseUrl) {
        if (!releaseUrl.startsWith(GITHUB_RELEASE_PAGE_PREFIX)) return;
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(releaseUrl)));
        } catch (final RuntimeException error) {
            Log.e(TAG, "Failed to open the verified GitHub release page.", error);
            Toast.makeText(this, R.string.update_open_failed, Toast.LENGTH_LONG).show();
        }
    }

    private void publishRtFireTuning() {
        ProbeBridge.setRtFireTuning(
                rtFireStrengthPercent / 100.0f,
                rtFireTurbulencePercent / 100.0f,
                rtFireSmokePercent / 100.0f);
    }

    private void publishRtGlassTuning() {
        ProbeBridge.setRtGlassTuning(
                rtGlassVisibilityPercent > 0,
                rtGlassTransmissionPercent / 100.0f,
                rtGlassIorHundredths / 100.0f,
                rtGlassRoughnessPercent / 100.0f);
    }

    private void restoreAuthoredRtLabTuning() {
        rtWaterfallWidthPercent = 100;
        rtRoofOverrideEnabled = false;
        rtRoofOpenPercent = 0;
        rtDawnOverrideEnabled = false;
        rtDawnRevealPercent = 0;
        rtFogDensityPercent = 100;
        rtFireStrengthPercent = 100;
        rtFireTurbulencePercent = 100;
        rtFireSmokePercent = 100;
        rtGlassVisibilityPercent = 0;
        rtGlassTransmissionPercent = 94;
        rtGlassIorHundredths = 152;
        rtGlassRoughnessPercent = 12;
        rtLightGroup = 0;
        for (int index = 0; index < rtLightHueDegrees.length; ++index) {
            rtLightHueDegrees[index] = 0;
            rtLightIntensityPercent[index] = 100;
        }
        rtWorkloadPreset = 1;
        ProbeBridge.resetRtSceneTuning();
    }

    private void continueAfterEnding() {
        playSound("ui_select", 0.18f);
        endingOverlayVisible = false;
        endingOverlayDismissed = true;
        rtLabNewlyUnlocked = false;
        firstMenu = false;
        hideMenu();
    }

    private void restartAfterEnding() {
        playSound("ui_select", 0.18f);
        endingOverlayVisible = false;
        resetRoute();
        firstMenu = false;
        hideMenu();
    }

    private void updateDeathRecoveryPresentation(int lifePhase) {
        lastPlayerLifePhase=lifePhase;
        if(deathOverlayVisible && lifePhase==PLAYER_ALIVE && !campaignFromDeath && !confirmedRetryPending) {
            deathOverlayVisible=false;
            if(retryPending) { retryPending=false; firstMenu=false; hideMenu(); }
            else showMainMenu(false);
        }
    }

    private void retryEncounter() {
        if (retryPending || (campaignFromDeath && campaignMenuVisible)) {
            return;
        }
        final boolean confirmed;
        try { confirmed=ProbeBridge.getConfirmedRetryMode(); }
        catch(RuntimeException | LinkageError unavailable) {
            Toast.makeText(this,R.string.retry_unavailable,Toast.LENGTH_LONG).show();return;
        }
        if(confirmed) {
            CampaignMenuState before=null;
            try { before=CampaignMenuState.decode(ProbeBridge.getCampaignState()); }
            catch(RuntimeException | LinkageError unavailable) { /* No legacy substitution. */ }
            if(!campaignConfigured || before==null || !before.current(surfaceRequestGeneration) || before.pending()) {
                campaignDeathMessage=CAMPAIGN_SURFACE_UNAVAILABLE;renderDeathOverlay();return;
            }
            confirmedRetryRequestFloor=before.ackRequest;
        }
        clearVerticalProofFeedbackSelection();
        final int checkpoint = ProbeBridge.retryEncounter();
        if (checkpoint < 0) {
            Toast.makeText(this, R.string.retry_unavailable, Toast.LENGTH_LONG).show();
            return;
        }
        stopChapterAmbience();
        stopKitAnkleFoley();
        ++delayedGameplayFeedbackGeneration;
        stopPrivateLichRevivalAudio();
        campaignFromDeath=confirmed;
        campaignDeathMessage=null;
        retryPending = true;
        confirmedRetryPending=confirmed;
        confirmedRetryStarted=SystemClock.uptimeMillis();
        if(confirmed) {
            campaignDeathLoadRequest=0;campaignDeathLoadCommitted=false;
            campaignRequest=0;campaignLoadedReady=false;
            handler.removeCallbacks(refreshCampaignMenu);handler.post(refreshCampaignMenu);
        }
        suspendAndResetWaterfall();
        if(!confirmed)applyCheckpointViewPose(checkpoint);
        clearTouchState();
        pushViewControls();
        Toast.makeText(this, R.string.retrying_encounter, Toast.LENGTH_SHORT).show();
    }

    private void failConfirmedRetry(String message) {
        confirmedRetryPending=false;retryPending=false;
        campaignDeathMessage=message;campaignFromDeath=true;
        // Keep failed/unavailable recovery visibly paused; never heal/reset or
        // close on an Alive publication which lacks its owning RT presentation.
        setGameplayPaused(true);clearTouchState();
        returnToDeathFromCampaign();
    }

    private void restartAfterDeath() {
        if (retryPending || (campaignFromDeath && campaignMenuVisible)) return;
        campaignFromDeath=false;
        campaignDeathMessage=null;
        // Keep the death menu paused until the simulation owner acknowledges
        // Alive, just as Retry Encounter does. An old Dead publication must
        // not reopen the menu between the reset request and its application.
        retryPending = true;
        resetRoute();
        firstMenu = false;
    }

    private final Runnable runtimePoll = new Runnable() {
        @Override
        public void run() {
            if(openingBenchmarkRecoveryRejected)return;
            try {
                if (benchmarkAutomationId != null && !benchmarkAutomationFinishing &&
                        SystemClock.elapsedRealtime() - benchmarkAutomationStartedAt >=
                            BENCHMARK_AUTOMATION_TIMEOUT_MS) {
                    finishBenchmarkAutomation(3);
                }
                final int state = ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration);
                if (debugMotionActive) {
                    final int motionStatus = ProbeBridge.getDebugMotionEvidenceStatus();
                    if (motionStatus == 3 || motionStatus == 4) {
                        ProbeBridge.finishDebugMotionEvidence();
                        restoreUiAfterDebugMotion();
                        Log.i(TAG, "Debug motion evidence finished: status=" + motionStatus);
                    }
                }
                int motionGraphicsState = PerformanceProfileRequest.PresentationGate.READY;
                if (pendingDebugMotion != null && pendingDebugMotionGraphics != null) {
                    motionGraphicsState = pendingDebugMotionGraphics.poll(ProbeBridge.getGraphicsSnapshot(),
                            surfaceRequestGeneration, SystemClock.elapsedRealtime());
                    if (motionGraphicsState == PerformanceProfileRequest.PresentationGate.FAILED) {
                        pendingDebugMotion = pendingDebugMotionId = null;
                        pendingDebugMotionGraphics = null;
                        debugAutomationAutostart = false;
                        Log.e(TAG, "Performance motion cancelled before arming: graphics ownership or30s deadline.");
                    }
                }
                surfaceStarted = resumed && surfaceAvailable && surfaceRequestGeneration != 0 && state == 1;
                if(startupUiVisible) {
                    if(isMenuRuntimeReady())showMainMenu(false);
                    else if((state==2 || state==3) && startupShownRuntime!=state)showStartupLoading();
                }
                updateChapterDialoguePresentation(state);
                if (updateCombatTeachingPrompt(state)) scheduleCombatTeachingPromptPoll();
                else cancelCombatTeachingPromptPoll();
                if (musicPlayback != null) musicPlayback.setSuspended(!resumed || !surfaceStarted ||
                        state != 1 || menuVisible || diagnosticsVisible || debugMotionActive || pendingDebugMotion != null);
                if (state == 1) {
                    updateReadyRtLabel();
                    rtStatus.setTextColor(0xFFFFD07A);
                    // Both values come from one immutable simulation publication.
                    final long vitalityState = ProbeBridge.getPlayerVitalityState();
                    final int vitality = (int) vitalityState;
                    final int maximumVitality = (int) ((vitalityState >>> 32) & 0x7fffffffL);
                    final boolean halfHeart = vitalityState < 0;
                    final int lifePhase = ProbeBridge.getPlayerLifePhase();
                    final int finaleEndingPhase = ProbeBridge.getFinaleEndingPhase();
                    if (vitality != lastPlayerVitality || maximumVitality != lastPlayerMaxVitality || halfHeart != lastPlayerHalfHeart)
                        updateVitalityHud(vitality, maximumVitality, halfHeart);
                    updateDeathRecoveryPresentation(lifePhase);
                    final boolean showHud = preferences.getBoolean("show_hud", true);
                    if (!menuVisible && !benchmarkRunning && !debugCaptureUiSuppressed)
                        rtStatus.setVisibility(showHud && InterfacePreferences.read(preferences).routineStatus ? View.VISIBLE : View.GONE);
                    final boolean showGameplayActions = !debugCaptureUiSuppressed &&
                            !menuVisible && !diagnosticsVisible && !benchmarkRunning &&
                            !endingOverlayVisible && showHud && lifePhase == PLAYER_ALIVE &&
                            !controllerMode;
                    if (showGameplayActions) {
                        attackButton.setVisibility(View.VISIBLE);
                        parryButton.setVisibility(View.VISIBLE);
                        dodgeButton.setVisibility(View.VISIBLE);
                        if (runButton != null) runButton.setVisibility(View.GONE);
                    } else if (runButton != null) {
                        runButton.setVisibility(View.GONE);
                    }
                    updateContextualControls(!debugCaptureUiSuppressed && !menuVisible &&
                            !diagnosticsVisible && !benchmarkRunning && !endingOverlayVisible &&
                            showHud && lifePhase == PLAYER_ALIVE);
                    if (!debugCaptureUiSuppressed && !menuVisible && !benchmarkRunning && showHud &&
                            lifePhase != PLAYER_DEAD) {
                        vitalityStatus.setVisibility(View.VISIBLE);
                    }
                    if (lifePhase != PLAYER_ALIVE) {
                        clearTouchState();
                        attackButton.setVisibility(View.GONE);
                        parryButton.setVisibility(View.GONE);
                        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
                        if (runButton != null) runButton.setVisibility(View.GONE);
                        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
                    }
                    if (lifePhase == PLAYER_DEAD && !debugMotionActive) showDeathOverlay();
                    if (finaleEndingPhase == FINALE_ENDING_COMPLETE && !benchmarkRunning && !debugMotionActive &&
                            benchmarkAutomationId == null) {
                        final boolean unlockGranted = persistRtLabUnlockIfEligible();
                        if (unlockGranted && endingOverlayVisible) {
                            endingOverlayVisible = false;
                        }
                        showEndingOverlay();
                    }
                    if (debugAutomationAutostart && menuVisible && !deathOverlayVisible && !endingOverlayVisible &&
                            (pendingDebugMotionGraphics == null || motionGraphicsState == PerformanceProfileRequest.PresentationGate.READY)) hideMenu();
                    if (pendingDebugMotion != null) {
                        if (motionGraphicsState == PerformanceProfileRequest.PresentationGate.READY) {
                            pendingDebugMotionGraphics = null;
                            final String scenario = pendingDebugMotion, runId = pendingDebugMotionId;
                            pendingDebugMotion = pendingDebugMotionId = null;
                            suppressUiForDebugCapture();
                            debugMotionActive = ProbeBridge.requestDebugMotionEvidence(scenario, runId);
                            if (!debugMotionActive) {
                                restoreUiAfterDebugMotion();
                                Log.e(TAG, "Debug motion evidence request rejected.");
                            }
                            debugAutomationAutostart = false;
                        }
                    } else if (pendingDebugCheckpoint >= 0) {
                        applyCheckpointViewPose(pendingDebugCheckpoint);
                        clearTouchState();
                        final int checkpoint = pendingDebugCheckpoint;
                        pendingDebugCheckpoint = -1;
                        if (pendingDebugCapture) {
                            suppressUiForDebugCapture();
                            pendingDebugCapture = false;
                            if (!ProbeBridge.requestDebugCaptureCheckpoint(checkpoint)) {
                                Log.e(TAG, "Debug capture checkpoint request rejected: " + checkpoint);
                            }
                        } else if (!ProbeBridge.requestDebugCheckpoint(checkpoint)) {
                            Log.e(TAG, "Debug checkpoint request rejected: " + checkpoint);
                        }
                        debugAutomationAutostart = false;
                    } else if (pendingDebugCombatPractice >= 0) {
                        final int enemyKind = pendingDebugCombatPractice;
                        pendingDebugCombatPractice = -1;
                        clearTouchState();
                        if (!ProbeBridge.requestDebugCombatPractice(enemyKind)) {
                            Log.e(TAG, "Debug combat practice request rejected: " + enemyKind);
                        }
                        debugAutomationAutostart = false;
                    } else if (pendingDebugReplay) {
                        pendingDebugReplay = false;
                        viewControls[0] = 0.0f;
                        viewControls[1] = -0.04f;
                        clearTouchState();
                        if (!ProbeBridge.requestDebugRouteReplay()) {
                            Log.e(TAG, "Debug route replay request rejected.");
                        }
                        debugAutomationAutostart = false;
                    }
                } else if (state == 2) {
                    layoutRtStatus(false);
                    updateContextualControls(false);
                    if (runButton != null) runButton.setVisibility(View.GONE);
                    if (crouchButton != null) crouchButton.setVisibility(View.GONE);
                    rtStatus.setText(R.string.rt_unsupported);
                    rtStatus.setContentDescription(getString(R.string.rt_unsupported));
                    rtStatus.setTextColor(0xFFFF8A7A);
                    if (!autoDiagnosticsShown && !startupUiVisible) {
                        autoDiagnosticsShown = true;
                        showDiagnostics(false);
                    }
                } else if (state == 3) {
                    layoutRtStatus(false);
                    updateContextualControls(false);
                    if (runButton != null) runButton.setVisibility(View.GONE);
                    if (crouchButton != null) crouchButton.setVisibility(View.GONE);
                    rtStatus.setText(R.string.rt_error);
                    rtStatus.setContentDescription(getString(R.string.rt_error));
                    rtStatus.setTextColor(0xFFFF8A7A);
                    if (!autoDiagnosticsShown && !startupUiVisible) {
                        autoDiagnosticsShown = true;
                        showDiagnostics(true);
                    }
                } else {
                    updateContextualControls(false);
                    if (runButton != null) runButton.setVisibility(View.GONE);
                    if (crouchButton != null) crouchButton.setVisibility(View.GONE);
                    rtStatus.setText(R.string.rt_starting);
                }

                updateKitCompassHud(state);
                if (benchmarkAutomationId != null && !benchmarkAutomationFinishing) {
                    if (state == 2 || state == 3) {
                        finishBenchmarkAutomation(3);
                    } else if (benchmarkAutomationPending && !benchmarkRunning && resumed && state == 1) {
                        startBenchmark();
                        if (!benchmarkRunning) finishBenchmarkAutomation(3);
                    }
                }
                if (benchmarkRunning && !openingBenchmarkPending()) {
                    final int benchmarkStatus = ProbeBridge.getBenchmarkStatus();
                    if (benchmarkStatus == 1) {
                        final String progress = ProbeBridge.getBenchmarkProgress();
                        updateBenchmarkProgress(getString(R.string.benchmark_running_label),
                            progress.isEmpty()?getString(R.string.benchmark_starting):progress);
                        rtStatus.setVisibility(View.VISIBLE);
                        menuButton.setVisibility(View.GONE);
                        attackButton.setVisibility(View.GONE);
                        parryButton.setVisibility(View.GONE);
                        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
                        if (runButton != null) runButton.setVisibility(View.GONE);
                        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
                        updateContextualControls(false);
                        vitalityStatus.setVisibility(View.GONE);
                        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
                    } else if (benchmarkStatus == 2 || benchmarkStatus == 3) {
                        latestBenchmarkReport = ProbeBridge.getBenchmarkReport();
                        if (latestBenchmarkReport.isEmpty()) {
                            latestBenchmarkReport = getString(R.string.benchmark_interrupted);
                        }
                        if (benchmarkAutomationId != null) finishBenchmarkAutomation(benchmarkStatus);
                        else showBenchmarkReport(benchmarkStatus == 2);
                    }
                }

                if (isDebuggableApp() && developerOverlayVisible && state == 1 &&
                        !menuVisible && !diagnosticsVisible && !benchmarkRunning) {
                    final String overlayText = ProbeBridge.getDeveloperOverlayText();
                    if (campaignTestNamespace != null) {
                        // Mirror the developer overlay into logcat for isolated touch walkthroughs.
                        final int start = overlayText.indexOf("\nPOSE ");
                        final int end = start < 0 ? -1 : overlayText.indexOf('\n', start + 1);
                        if (end > start) {
                            final String pose = overlayText.substring(start + 1, end);
                            if (!pose.equals(lastCampaignTestPose)) {
                                lastCampaignTestPose = pose;
                                Log.d("HordeCampaignWalk", pose);
                            }
                        }
                    }
                    developerOverlay.setText(overlayText);
                    developerOverlay.setVisibility(overlayText.isEmpty() ? View.GONE : View.VISIBLE);
                    developerOverlay.bringToFront();
                } else {
                    developerOverlay.setVisibility(View.GONE);
                }

                if (keeperRevealTitle != null) {
                    final float titleOpacity = !menuVisible && !diagnosticsVisible && !graphicsVisible &&
                            !rtLabVisible && !playtestReportVisible && !benchmarkRunning &&
                            !debugCaptureUiSuppressed && resumed && state == 1 ?
                            ProbeBridge.getKeeperRevealTitleOpacity() : 0;
                    keeperRevealTitle.setAlpha(Math.max(0, Math.min(1, titleOpacity)));
                    keeperRevealTitle.setVisibility(titleOpacity > 0 ? View.VISIBLE : View.GONE);
                }

                // Platform feedback is meaningful only while this exact RT surface is
                // active. Native teardown discards its pending transport queue, so a
                // pre-Home event can neither play in the background nor replay after
                // the new surface resumes.
                updatePrivateLichRevivalAudio(state);
                if (resumed && surfaceStarted && state == 1) {
                    final long[] platformEvents = ProbeBridge.drainPlatformEvents();
                    final int latestAmbienceSignal=ChapterAmbienceFeedback.latestSignalIndex(platformEvents);
                    for (int eventIndex = 0; !debugMotionActive && eventIndex + 2 < platformEvents.length; eventIndex += 3) {
                    final long metadata = platformEvents[eventIndex];
                    final long stereoGains = platformEvents[eventIndex + 1];
                    final long verticalMetadata = platformEvents[eventIndex + 2];
                    final int eventType = (int) (metadata & 0xffL);
                    final int targetEntity = (int) ((metadata >>> 16) & 0xffL);
                    final int eventAudioCue = (int) ((metadata >>> 24) & 0xffL);
                    final long eventSequence = (metadata >>> 32) & 0xffffffffL;
                    switch (eventType) {
                        case PrivateLichRevivalAudio.EVENT_TYPE: // LichRevivalCry; no damage/haptic mapping.
                            if(privateLichRevivalAudio!=null)privateLichRevivalAudio.start(metadata,stereoGains,
                                delayedGameplayFeedbackGeneration,privateRevivalAudible(state),
                                preferences.getInt("sfx_volume",70)/100.f,privateRevivalDuck());
                            break;
                        case PLATFORM_EVENT_FOREST_BIRD:
                        case PLATFORM_EVENT_FOREST_CRICKETS:
                        case PLATFORM_EVENT_POND_FROGS:
                        case ChapterAmbienceFeedback.TOMB_DRIP:
                        case ChapterAmbienceFeedback.ROPE_CONTACT:
                        case ChapterAmbienceFeedback.FOREST_FOLIAGE:
                        case ChapterAmbienceFeedback.BELLWETHER_HEARTH:
                        case ChapterAmbienceFeedback.BELLWETHER_PIG_GRUNT:
                        case ChapterAmbienceFeedback.BELLWETHER_HEN_CLUCK:
                        case ChapterAmbienceFeedback.BELLWETHER_WATERWHEEL_CREAK:
                            if(eventIndex==latestAmbienceSignal)
                                playChapterAmbience(stereoGains, ChapterAmbienceFeedback.soundKey(eventType));
                            break;
                        case PLATFORM_EVENT_FOREST_BIRD_STOPPED:
                        case ChapterAmbienceFeedback.LOCAL_STOPPED:
                            if(eventIndex==latestAmbienceSignal)stopChapterAmbience();
                            break;
                        case KitAnkleFeedback.EVENT_TYPE:
                            final String ankleKey = KitAnkleFeedback.soundKey(eventAudioCue);
                            if (ankleKey != null && stereoGains != 0 && chapterSceneSfxAudible())
                                kitAnkleStream = replaceChapterOneShot(kitAnkleStream, stereoGains, ankleKey);
                            break;
                        case PLATFORM_EVENT_PLAYER_WET_FOOTSTEP:
                            playSpatialSound(wetFootstepSoundKey(playerStepVariant++), PLAYER_WET_FOOTSTEP_GAIN,
                                    stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_WATERFALL_CONTACT:
                            playSpatialSound("water_stream_contact", 0.45f,
                                    stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_PLAYER_FOOTSTEP:
                            final String dryStepKey = DryFootstepFeedback.soundKey(eventAudioCue);
                            if (dryStepKey != null) playSpatialSound(dryStepKey, PLAYER_DRY_FOOTSTEP_GAIN,
                                    stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_PLAYER_SWING:
                            if (isDebuggableApp()) {
                                Log.i(TAG, "HORDE_PLAYER_SWING_FEEDBACK sequence=" + eventSequence +
                                        " sound=1 haptic=1");
                            }
                            playSpatialSound((swingVariant++ & 1) == 0 ?
                                    "sword_swing_1" : "sword_swing_2", 0.28f,
                                    stereoGains, verticalMetadata);
                            performHaptic(HAPTIC_SWING);
                            break;
                        case PLATFORM_EVENT_PLAYER_DAMAGED:
                            performHaptic(HAPTIC_DAMAGE);
                            break;
                        case PLATFORM_EVENT_PLAYER_KILLED:
                            performHaptic(HAPTIC_FATAL);
                            break;
                        case PLATFORM_EVENT_ENEMY_FOOTSTEP:
                            playSpatialSound((enemyStepVariant++ & 1) == 0 ?
                                    "skeleton_step_1" : "skeleton_step_2", 0.11f,
                                    stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_ENEMY_ATTACK_STARTED:
                            playSpatialSound("skeleton_attack", 0.22f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_PARRY_PREPARE_CUE:
                            if (!menuVisible && !diagnosticsVisible && !graphicsVisible &&
                                    !deathOverlayVisible && !endingOverlayVisible) {
                                playSpatialSound("sword_hit_1", 0.18f, stereoGains, verticalMetadata);
                            }
                            break;
                        case PLATFORM_EVENT_LICH_DISCHARGE_WARNING:
                            if (!menuVisible && !diagnosticsVisible && !graphicsVisible &&
                                    !deathOverlayVisible && !endingOverlayVisible) {
                                playSpatialSound("skeleton_attack", 0.16f, stereoGains, verticalMetadata);
                            }
                            break;
                        case PLATFORM_EVENT_ENEMY_HIT:
                        case CombatAudioFeedback.GUARD_BLOCK_EVENT: {
                            final String combatKey = CombatAudioFeedback.soundKey(eventType, eventAudioCue,
                                    !menuVisible && !diagnosticsVisible && !graphicsVisible &&
                                    !rtLabVisible && !playtestReportVisible && !benchmarkRunning &&
                                    !deathOverlayVisible && !endingOverlayVisible);
                            if (combatKey != null) {
                                // The Keeper cue contains its own impact; no fencing
                                // layer. A held block never claims the parry haptic.
                                playSpatialSound(combatKey, CombatAudioFeedback.gain(eventType,eventAudioCue),
                                        stereoGains, verticalMetadata);
                            }
                            break;
                        }
                        case PLATFORM_EVENT_ENEMY_DEFEATED:
                            // Preserve the authored separation between the sword impact
                            // and the fall cue while retaining the event's spatial gains.
                            final long feedbackGeneration = delayedGameplayFeedbackGeneration;
                            handler.postDelayed(
                                    () -> {
                                        if (feedbackGeneration == delayedGameplayFeedbackGeneration) {
                                            playSpatialSound("skeleton_falling_bones", 0.24f,
                                                    stereoGains, verticalMetadata);
                                        }
                                    },
                                    ENEMY_IMPACT_FALL_DELAY_MILLISECONDS);
                            break;
                        case PLATFORM_EVENT_LICH_CHARGE_STARTED:
                            playSpatialSound("lich_charge", 0.38f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_LICH_IMPACT:
                            playSpatialSound("lich_impact", 0.55f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_LICH_DEFEATED:
                            playSpatialSound("keeper_death", 0.28f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_CHEST_UNLOCKED:
                            playSpatialSound("chest_unlock", 0.82f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_CHEST_OPENED:
                            playSpatialSound("chest_open", 1.0f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_TORCH_EXTINGUISHED:
                            playSpatialSound("torch_extinguish", 0.78f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_SKELETON_INCIDENTAL:
                            playSpatialSound("skeleton_idle_rattle", 0.10f, stereoGains, verticalMetadata);
                            break;
                        case PLATFORM_EVENT_SKELETON_ENCOUNTER_WARNING:
                            if (!menuVisible && !diagnosticsVisible && !graphicsVisible &&
                                    !deathOverlayVisible && !endingOverlayVisible) {
                                playSpatialSound("skeleton_idle_rattle", 0.22f,
                                        stereoGains, verticalMetadata);
                            }
                            break;
                        case PLATFORM_EVENT_PLAYER_SWORD_ATTACHMENT_CHANGED:
                            final String equipmentKey = EquipmentAudioFeedback.soundKey(
                                    eventType, eventAudioCue, !menuVisible &&
                                    !diagnosticsVisible && !graphicsVisible &&
                                    !deathOverlayVisible && !endingOverlayVisible);
                            if (equipmentKey != null) {
                                playSound(equipmentKey,
                                        eventAudioCue == EQUIPMENT_AUDIO_SWORD_DRAW ? 0.26f : 0.24f);
                            }
                            break;
                        case PLATFORM_EVENT_KEEPER_REVEAL_STARTED:
                            // Chapter dialogue owns the admitted Keeper lines now.
                            // Consume this legacy gameplay event without duplicating playback.
                            break;
                        case PLATFORM_EVENT_KEEPER_WARNING:
                            // See PLATFORM_EVENT_KEEPER_REVEAL_STARTED.
                            break;
                        case PLATFORM_EVENT_KEEPER_COMBAT_READY:
                            // Readiness has no separate admitted sound; title polls the snapshot.
                            break;
                        case PLATFORM_EVENT_PLAYER_PARRY_SUCCEEDED:
                            playSpatialSound("sword_hit_2", 0.46f, stereoGains, verticalMetadata);
                            performHaptic(HAPTIC_PARRY);
                            break;
                        default:
                            break;
                    }
                    }
                }
                updateWaterfallLoop();
                if (diagnosticsVisible && ++diagnosticsRefreshTick >= 5) {
                    diagnosticsRefreshTick = 0;
                    refreshDiagnosticsText();
                }
            } catch (final Throwable ignored) {
                // Native startup failures are already surfaced in the diagnostics panel.
            }
            handler.postDelayed(this, 180L);
        }
    };

    private boolean isDebuggableApp() {
        return (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0;
    }

    static boolean shouldRequireRayQueryCompute(final boolean debugBuild, final Intent intent) {
        return debugBuild && intent != null &&
                intent.getBooleanExtra(EXTRA_REQUIRE_RAYQUERY_COMPUTE, false);
    }

    @SuppressWarnings("deprecation")
    private void performHaptic(final int cue) {
        if (!resumed || !preferences.getBoolean("haptics_enabled", true)) return;

        try {
            if (vibrator != null && vibrator.hasVibrator()) {
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                    if (cue == HAPTIC_FATAL) {
                        vibrator.vibrate(VibrationEffect.createWaveform(
                                new long[]{0L, 70L, 55L, 120L},
                                new int[]{0, 210, 0, 255},
                                -1));
                    } else {
                        final long duration = cue == HAPTIC_DAMAGE ? 55L : cue == HAPTIC_PARRY ? 34L : 22L;
                        final int amplitude = cue == HAPTIC_DAMAGE ? 180 : cue == HAPTIC_PARRY ? 235 : 90;
                        vibrator.vibrate(VibrationEffect.createOneShot(duration, amplitude));
                    }
                } else if (cue == HAPTIC_FATAL) {
                    vibrator.vibrate(new long[]{0L, 70L, 55L, 120L}, -1);
                } else {
                    vibrator.vibrate(cue == HAPTIC_DAMAGE ? 55L : cue == HAPTIC_PARRY ? 34L : 22L);
                }
                return;
            }
        } catch (final RuntimeException error) {
            Log.w(TAG, "Direct vibration failed; using view haptic fallback.", error);
        }

        surfaceView.performHapticFeedback(
                cue == HAPTIC_FATAL ? HapticFeedbackConstants.LONG_PRESS :
                        cue == HAPTIC_PARRY ? HapticFeedbackConstants.CONTEXT_CLICK : HapticFeedbackConstants.CLOCK_TICK,
                HapticFeedbackConstants.FLAG_IGNORE_VIEW_SETTING);
    }

    private static boolean hasBellwetherRecordKeeper() {
        return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE &&
                (BuildConfig.BELLWETHER_COMBINED_RESIDENTS ||
                (!BuildConfig.BELLWETHER_ARTIFICER_CANDIDATE && !BuildConfig.BELLWETHER_SALVAGER_CANDIDATE &&
                        !BuildConfig.BELLWETHER_RELIC_DEALER_CANDIDATE));
    }

    private static boolean hasBellwetherWestRoundTrip() {
        return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE && BuildConfig.BELLWETHER_COMBINED_RESIDENTS &&
                BuildConfig.BELLWETHER_RELIC_DEALER_CANDIDATE;
    }

    static int checkpointId(final String name) {
        if (name == null) return -1;
        switch (name) {
            case "opening": return 0;
            case "skeleton": return 1;
            case "worst-bend": return 2;
            case "lantern-drop": return 3;
            case "skylight": return 4;
            case "yellow": return 5;
            case "blue": return 6;
            case "red": return 7;
            case "green": return 8;
            case "mirror": return 9;
            case "lich": return 10;
            case "finale-roof": return 11;
            case "two-enemy-combat": return 12;
            case "pbr-sword-closeup": return 100;
            case "pbr-torch-fire": return 101;
            case "player-body-grips": return 102;
            case "player-body-forward": return 103;
            case "player-fallback-forward": return 104;
            case "player-fallback-grips": return 105;
            case "player-body-owner-feedback": return 106;
            case "player-body-downward-cut": return 107;
            case "player-body-upward-slice": return 108;
            case "glass-transport": return 109;
            case "glass-fire-transport": return 110;
            case "glass-tinted-transport": return 111;
            case "glass-millimetre-closed": return 112;
            case "glass-edge-fresnel": return 113;
            case "lantern-chest-unlock": return 114;
            case "lantern-glass-production": return 115;
            case "lantern-held-high": return 116;
            case "lantern-held-low": return 117;
            case "lantern-glass-transmission": return 118;
            case "lantern-motion-extreme": return 119;
            case "lantern-sweep-high-forward": return 120;
            case "lantern-sweep-high-backward": return 121;
            case "lantern-sweep-high-left": return 122;
            case "lantern-sweep-high-right": return 123;
            case "lantern-sweep-high-diagonal": return 124;
            case "lantern-sweep-high-opposite": return 125;
            case "lantern-sweep-low-forward": return 126;
            case "lantern-sweep-low-backward": return 127;
            case "lantern-sweep-low-left": return 128;
            case "lantern-sweep-low-right": return 129;
            case "lantern-sweep-high-alt-camera": return 130;
            case "lantern-sweep-low-alt-camera": return 131;
            case "lantern-wall-high": return 132;
            case "lantern-wall-low": return 133;
            case "lantern-held-look-up": return 134;
            case "lantern-chest-held-high": return 135;
            case "player-viewmodel-grips": return 136;
            case "player-viewmodel-forward": return 137;
            case "player-viewmodel-downward-cut": return 138;
            case "player-viewmodel-upward-slice": return 139;
            case "player-viewmodel-look-up": return 140;
            case "player-viewmodel-look-down": return 141;
            case "player-viewmodel-lantern-high": return 142;
            case "player-viewmodel-lantern-low": return 143;
            case "player-viewmodel-lantern-low-parry": return 144;
            case "player-viewmodel-lantern-low-look-down": return 145;
            case "player-viewmodel-lantern-high-look-up": return 146;
            case "layout-c-wall-panel": return 147;
            case "layout-d-entry-breach": return 148;
            case "layout-a-waterfall-own-hole": return 149;
            case "layout-b-large-skylight": return 150;
            case "layout-e-finale-opening": return 151;
            case "dust-box-front": return 156;
            case "dust-box-oblique": return 157;
            case "dust-ellipsoid": return 158;
            case "dust-box-wall": return 159;
            case "player-torch-parry-clearance": return 160;
            case "world-route": return 190;
            case "world-route-staged": return 191;
            case "rescue-journey-start": return 192;
            case "bellwether-repeat-visit": return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE ? 329 : -1;
            case "bellwether-doorway-measurement": return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE ? 337 : -1;
            case BELLWETHER_BENCHMARK_TRACK:
                return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE ? BELLWETHER_BENCHMARK_CHECKPOINT : -1;
            case BELLWETHER_QUARTER_SCALE_TRACK:
                return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE && BuildConfig.TEMPORAL_UPSCALING &&
                        GraphicsPreferences.validScale(25, GraphicsPreferences.MIN_RENDER_SCALE_PERCENT)
                        ? BELLWETHER_QUARTER_SCALE_CHECKPOINT : -1;
            case "bellwether-resident-roundtrip-measurement":
                return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE &&
                        BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? 347 : -1;
            case "bellwether-west-roundtrip-measurement":
                return hasBellwetherWestRoundTrip() ? 349 : -1;
            case "bellwether-wayside-archive": return 331;
            case "bellwether-square-frontage": return 350;
            case "bellwether-square-waymarker": return 351;
            case "bellwether-wayside-archive-open": return 332;
            case "bellwether-wayside-register-recovered": return 333;
            case "bellwether-church-approach": return 334;
            case "bellwether-church-sign-from-square": return 362;
            case "bellwether-mill-yard": return 341;
            case "bellwether-river-landing": return 342;
            case "bellwether-rig-leak-trial": return 343;
            case "bellwether-record-keeper-handoff":
                return hasBellwetherRecordKeeper() ? 335 : -1;
            case "bellwether-mill-artificer": return BuildConfig.BELLWETHER_ARTIFICER_CANDIDATE && !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? 344 : -1;
            case "bellwether-mill-drive-tested": return BuildConfig.BELLWETHER_ARTIFICER_CANDIDATE && !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? 345 : -1;
            case "bellwether-salvager-shore": return BuildConfig.BELLWETHER_SALVAGER_CANDIDATE && !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? 346 : -1;
            case "bellwether-relic-dealer": return BuildConfig.BELLWETHER_RELIC_DEALER_CANDIDATE &&
                    !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? 348 : -1;
            case "chapter-landing-north": return 193;
            case "chapter-landing-east": return 194;
            case "chapter-landing-south": return 195;
            case "chapter-landing-west": return 196;
            case "chapter-landing-shaft": return 197;
            case "chapter-stone-portal-front": return 198;
            case "chapter-stone-portal-rear": return 199;
            case "chapter-stone-wall-corner": return 200;
            case "chapter-forest-first-bend": return 201;
            case "chapter-forest-second-bend": return 202;
            case "chapter-demo-endpoint": return 232;
            case "chapter-demo-endpoint-return": return 233;
            case "attack-ring-yellow-windup": return 234;
            case "attack-ring-yellow-contact": return 235;
            case "attack-ring-red-windup": return 236;
            case "attack-ring-red-contact": return 237;
            case "enemy-hit-fragments": return 238;
            case "chapter-forest-lookout": return 203;
            case "chapter-forest-lookout-left": return 228;
            case "chapter-forest-lookout-right": return 229;
            case "chapter-forest-retention-west": return 230;
            case "chapter-forest-retention-east": return 231;
            case "chapter-forest-clue-forward": return 226;
            case "chapter-forest-clue-reverse": return 227;
            case "chapter-keeper-death-held": return 204;
            case "chapter-keeper-death-dissolve": return 205;
            case "chapter-keeper-death-retired": return 206;
            case "chapter-keeper-mist-fading": return 221;
            case "chapter-keeper-mist-cleared": return 222;
            case "chapter-kit-reunion": return 207;
            case "chapter-kit-departure": return 208;
            case "chapter-stake-ascent": return 210;
            case "chapter-stake-pullup": return 211;
            case "chapter-stake-descent": return 212;
            case "chapter-stake-repeat-ascent": return 213;
            case "chapter-understory-close": return 214;
            case "chapter-deadwood-bank": return 215;
            case "chapter-lantern-side-wall-high": return 216;
            case "chapter-lantern-side-wall-low": return 217;
            case "chapter-niche-rect": return 218;
            case "chapter-niche-arch": return 219;
            case "chapter-niche-east": return 220;
            case "chapter-pine-near": return 223;
            case "chapter-pine-mid": return 224;
            case "chapter-pine-far": return 225;
            case "vertical-proof-ground": return 170;
            case "vertical-proof-raised": return 171;
            case "layout-c-wall-panel-upward": return 152;
            case "wall-panel-bottom": return 161;
            case "wall-panel-bottom-left": return 162;
            case "wall-panel-bottom-right": return 163;
            case "water-torch-near": return 180;
            case "water-torch-far": return 181;
            case "water-torch-oblique": return 182;
            case "water-torch-catchment": return 183;
            default: return -1;
        }
    }

    static int combatPracticeKind(final String name) {
        if ("combat-practice-parry".equals(name)) return DEBUG_COMBAT_PRACTICE_PARRY;
        if ("combat-practice-dodge".equals(name)) return DEBUG_COMBAT_PRACTICE_DODGE;
        return -1;
    }

    static boolean enablesVerticalProofFeedback(final boolean debugBuild, final int checkpoint) {
        return debugBuild && (checkpoint == 170 || checkpoint == 171);
    }

    private void selectVerticalProofFeedbackCheckpoint(final int checkpoint) {
        verticalProofFeedbackCheckpoint = enablesVerticalProofFeedback(isDebuggableApp(), checkpoint)
                ? checkpoint : -1;
        verticalProofFeedbackDiagnosticCount = 0;
    }

    private void clearVerticalProofFeedbackSelection() {
        verticalProofFeedbackCheckpoint = -1;
        verticalProofFeedbackDiagnosticCount = 0;
    }

    static int admittedDebugDustQuality(final Intent intent, final boolean debuggable,
            final int checkpoint, final boolean capture, final boolean replay,
            final boolean hasRtLabIntent, final boolean motionRequested) {
        if (intent == null || !intent.hasExtra(EXTRA_DEBUG_DUST)) return -1;
        final boolean checkpointCapture = checkpoint >= 0 && capture && !replay && !hasRtLabIntent &&
                !motionRequested && !intent.hasExtra(EXTRA_BENCHMARK_RUN_ID);
        final boolean motionValidation = motionRequested && checkpoint < 0 && !capture && !replay &&
                !hasRtLabIntent && !intent.hasExtra(EXTRA_BENCHMARK_RUN_ID);
        if (!debuggable || (!checkpointCapture && !motionValidation)) return -1;
        final Object raw = intent.getExtras() == null ? null : intent.getExtras().get(EXTRA_DEBUG_DUST);
        if (!(raw instanceof Integer)) return -1;
        final int quality = (Integer) raw;
        return quality >= 0 && quality <= 2 ? quality : -1;
    }

    static GraphicsPreferences.Values withDebugDustQuality(
            final GraphicsPreferences.Values current, final int dustQuality) {
        if (current == null || dustQuality < 0 || dustQuality > 2) return null;
        return new GraphicsPreferences.Values(current.scale, current.water, current.fire, current.cap,
                current.glassEnabled, current.shadow, current.mistEnabled, dustQuality);
    }

    // Material A/B only: ordinary coherent native graphics publication, no saving.
    static int admittedDebugWaterQuality(final Intent intent, final boolean debuggable,
            final int checkpoint, final boolean capture, final boolean replay,
            final boolean hasRtLabIntent, final boolean motionRequested) {
        if (intent == null || !debuggable || checkpoint < 180 || checkpoint > 183 ||
                !capture || replay || hasRtLabIntent || motionRequested ||
                intent.hasExtra(EXTRA_BENCHMARK_RUN_ID)) return -1;
        final int quality = intent.getIntExtra(EXTRA_DEBUG_WATER, -1);
        return quality == WATER_QUALITY_MOBILE || quality == WATER_QUALITY_HIGH ? quality : -1;
    }

    static GraphicsPreferences.Values withDebugWaterQuality(
            final GraphicsPreferences.Values current, final int waterQuality, final int requestedScale) {
        if (current == null || (waterQuality != WATER_QUALITY_MOBILE && waterQuality != WATER_QUALITY_HIGH)) return null;
        return new GraphicsPreferences.Values(requestedScale >= 50 && requestedScale <= 100 ? requestedScale : current.scale,
                waterQuality, current.fire, current.cap, current.glassEnabled, current.shadow,
                current.mistEnabled, current.dust);
    }

    static int admittedDebugRenderScale(final Intent intent) {
        if (intent == null) return -1;
        final int scale = intent.getIntExtra(EXTRA_DEBUG_SCALE, -1);
        return scale >= 50 && scale <= 100 ? scale : -1;
    }

    private void consumeDebugAutomationIntent(final Intent intent) {
        final int actorMode=ActorWorkerIntent.mode(intent,isDebuggableApp(),BuildConfig.ACTOR_WORKER_EXPERIMENT);
        if(actorMode>=0) {
            try {
                if(!ProbeBridge.requestActorWorkerExperiment(actorMode==1))
                    Log.w(TAG,"Actor CPU experiment is unavailable; no mode changed.");
            } catch(RuntimeException | LinkageError unavailable) {
                Log.w(TAG,"Actor CPU experiment request unavailable.");
            }
        }
        final boolean requireRayQueryCompute =
                shouldRequireRayQueryCompute(isDebuggableApp(), intent);
        ProbeBridge.setRequiredRayQueryCompute(requireRayQueryCompute);
        if (intent == null) {
            clearVerticalProofFeedbackSelection();
            return;
        }
        if (!isDebuggableApp()) {
            clearVerticalProofFeedbackSelection();
            if (intent.getBooleanExtra(EXTRA_DEBUG_CAPTURE, false)) {
                Log.w(TAG, "Rejected debug capture intent in a non-debuggable build.");
            }
            return;
        }
        final int requestedScale = admittedDebugRenderScale(intent);
        final String requestedCheckpointName = intent.getStringExtra(EXTRA_DEBUG_CHECKPOINT);
        final int requestedPractice = combatPracticeKind(requestedCheckpointName);
        final int requestedCheckpoint = requestedPractice >= 0 ? -1 : checkpointId(requestedCheckpointName);
        selectVerticalProofFeedbackCheckpoint(requestedCheckpoint);
        final boolean requestedReplay = intent.getBooleanExtra(EXTRA_DEBUG_REPLAY, false);
        final boolean requestedCapture = intent.getBooleanExtra(EXTRA_DEBUG_CAPTURE, false);
        final String requestedMotion = intent.getStringExtra(EXTRA_DEBUG_MOTION);
        final String requestedMotionId = intent.getStringExtra(EXTRA_DEBUG_MOTION_ID);
        if (intent.hasExtra(EXTRA_DEBUG_OVERLAY)) {
            developerOverlayVisible = intent.getBooleanExtra(EXTRA_DEBUG_OVERLAY, false);
        }
        final boolean gpuTimingEnabled = intent.getBooleanExtra(EXTRA_DEBUG_GPU_TIMING, true);
        ProbeBridge.setGpuTimingEnabled(gpuTimingEnabled);
        final boolean hasRtLabIntent = intent.getBooleanExtra(EXTRA_DEBUG_RT_LAB, false) ||
                intent.hasExtra(EXTRA_DEBUG_RT_WATERFALL) || intent.hasExtra(EXTRA_DEBUG_RT_ROOF) ||
                intent.hasExtra(EXTRA_DEBUG_RT_DAWN) || intent.hasExtra(EXTRA_DEBUG_RT_FOG) ||
                intent.hasExtra(EXTRA_DEBUG_RT_LIGHT_GROUP) || intent.hasExtra(EXTRA_DEBUG_RT_LIGHT_HUE) ||
                intent.hasExtra(EXTRA_DEBUG_RT_LIGHT_INTENSITY) ||
                intent.hasExtra(EXTRA_DEBUG_RT_FIRE_STRENGTH) ||
                intent.hasExtra(EXTRA_DEBUG_RT_FIRE_TURBULENCE) ||
                intent.hasExtra(EXTRA_DEBUG_RT_FIRE_SMOKE) || intent.hasExtra(EXTRA_DEBUG_RT_WORKLOAD);
        final boolean motionRequested = requestedMotion != null && requestedMotionId != null &&
                requestedCheckpoint < 0 && !requestedReplay && !requestedCapture && !hasRtLabIntent &&
                !intent.hasExtra(EXTRA_BENCHMARK_RUN_ID);
        final boolean quarterScaleTrack = BELLWETHER_QUARTER_SCALE_TRACK.equals(requestedCheckpointName);
        if (quarterScaleTrack || BELLWETHER_BENCHMARK_TRACK.equals(requestedCheckpointName)) {
            final int trackCheckpoint = quarterScaleTrack ? BELLWETHER_QUARTER_SCALE_CHECKPOINT : BELLWETHER_BENCHMARK_CHECKPOINT;
            if (requestedCheckpoint != trackCheckpoint || surfaceView != null ||
                    requestedReplay || requestedCapture || requestedMotion != null || hasRtLabIntent ||
                    !gpuTimingEnabled || intent.hasExtra(EXTRA_DEBUG_SCALE) || intent.hasExtra(EXTRA_DEBUG_DUST) ||
                    intent.hasExtra(EXTRA_DEBUG_WATER) || intent.hasExtra(EXTRA_BENCHMARK_RUN_ID)) {
                Log.w(TAG, "Bellwether track requires a fresh candidate launch with fixed graphics and GPU timing.");
                return;
            }
            setNativeGraphics(new GraphicsPreferences.Values(quarterScaleTrack ? 25 : 50, WATER_QUALITY_MOBILE, GraphicsPreferences.FIRE_LOW,
                    30, true, GraphicsPreferences.SHADOW_CURRENT, false, 0));
            bellwetherBenchmarkTrackLaunch = true;
        }
        if (requestedPractice >= 0 && (requestedCapture || requestedReplay || hasRtLabIntent ||
                intent.hasExtra(EXTRA_BENCHMARK_RUN_ID) || motionRequested)) {
            Log.w(TAG, "Rejected combat practice combined with capture, benchmark, replay, RT lab, or motion work.");
            clearVerticalProofFeedbackSelection();
            return;
        }
        final int requestedDustQuality = admittedDebugDustQuality(intent, true, requestedCheckpoint,
                requestedCapture, requestedReplay, hasRtLabIntent, motionRequested);
        if (requestedDustQuality >= 0) {
            final GraphicsPreferences.Values debugGraphics = withDebugDustQuality(
                    graphicsConfirmed, requestedDustQuality);
            if (debugGraphics != null) setNativeGraphics(debugGraphics);
        } else if (intent.hasExtra(EXTRA_DEBUG_DUST)) {
            Log.w(TAG, "Rejected debug Dust override outside a valid Debug capture or motion validation.");
        }
        // Apply the scalar override after the full Dust tuple: that tuple uses
        // the saved settings scale and would otherwise erase this request.
        if (requestedScale >= 50) {
            ProbeBridge.setRenderScale(requestedScale / 100.0f);
        }
        if (hasRtLabIntent) {
            debugRtLabAccess = true;
            rtWaterfallWidthPercent = Math.max(25, Math.min(200,
                    intent.getIntExtra(EXTRA_DEBUG_RT_WATERFALL, rtWaterfallWidthPercent)));
            if (intent.hasExtra(EXTRA_DEBUG_RT_ROOF)) {
                rtRoofOverrideEnabled = true;
                rtRoofOpenPercent = Math.max(0, Math.min(100, intent.getIntExtra(EXTRA_DEBUG_RT_ROOF, 0)));
            }
            if (intent.hasExtra(EXTRA_DEBUG_RT_DAWN)) {
                rtDawnOverrideEnabled = true;
                rtDawnRevealPercent = Math.max(0, Math.min(100, intent.getIntExtra(EXTRA_DEBUG_RT_DAWN, 0)));
            }
            rtFogDensityPercent = Math.max(0, Math.min(200,
                    intent.getIntExtra(EXTRA_DEBUG_RT_FOG, rtFogDensityPercent)));
            rtLightGroup = Math.max(0, Math.min(3,
                    intent.getIntExtra(EXTRA_DEBUG_RT_LIGHT_GROUP, rtLightGroup)));
            rtLightHueDegrees[rtLightGroup] = Math.max(-180, Math.min(180,
                    intent.getIntExtra(EXTRA_DEBUG_RT_LIGHT_HUE, rtLightHueDegrees[rtLightGroup])));
            rtLightIntensityPercent[rtLightGroup] = Math.max(0, Math.min(200,
                    intent.getIntExtra(EXTRA_DEBUG_RT_LIGHT_INTENSITY, rtLightIntensityPercent[rtLightGroup])));
            rtFireStrengthPercent = Math.max(0, Math.min(200,
                    intent.getIntExtra(EXTRA_DEBUG_RT_FIRE_STRENGTH, rtFireStrengthPercent)));
            rtFireTurbulencePercent = Math.max(0, Math.min(200,
                    intent.getIntExtra(EXTRA_DEBUG_RT_FIRE_TURBULENCE, rtFireTurbulencePercent)));
            rtFireSmokePercent = Math.max(0, Math.min(200,
                    intent.getIntExtra(EXTRA_DEBUG_RT_FIRE_SMOKE, rtFireSmokePercent)));
            rtWorkloadPreset = Math.max(0, Math.min(2,
                    intent.getIntExtra(EXTRA_DEBUG_RT_WORKLOAD, rtWorkloadPreset)));
            publishRtSceneTuning();
            publishRtLightTuning();
            publishRtFireTuning();
            ProbeBridge.setRtWorkloadPreset(rtWorkloadPreset);
        }
        final int requestedWaterQuality = admittedDebugWaterQuality(intent, true,
                requestedCheckpoint, requestedCapture, requestedReplay, hasRtLabIntent, motionRequested);
        if (requestedWaterQuality >= 0) {
            GraphicsPreferences.Values waterCapture = withDebugWaterQuality(
                    graphicsConfirmed, requestedWaterQuality, requestedScale);
            if (requestedDustQuality >= 0) waterCapture = withDebugDustQuality(waterCapture, requestedDustQuality);
            if (waterCapture != null) setNativeGraphics(waterCapture);
        }
        PerformanceProfileRequest.PresentationGate motionGraphics = null;
        if (intent.hasExtra(PerformanceProfileRequest.EXTRA)) {
            final GraphicsPreferences.Values performance = PerformanceProfileRequest.resolve(
                    intent, BuildConfig.DEBUG, motionRequested, hasRtLabIntent, graphicsConfirmed);
            if (performance == null) {
                Log.w(TAG, "Rejected performance profile outside the typed noncombat 40% Debug route.");
                return;
            }
            // Coherent native publication only. Saved/confirmed preferences stay intact.
            final long serial = ProbeBridge.setGraphicsSettings(performance.scale, performance.water,
                    performance.fire, performance.cap, performance.glassEnabled, performance.shadow,
                    performance.mistEnabled, performance.dust);
            motionGraphics = new PerformanceProfileRequest.PresentationGate(performance,
                    serial, surfaceRequestGeneration, SystemClock.elapsedRealtime());
        }
        if (requestedCheckpoint >= 0 || requestedReplay || hasRtLabIntent || motionRequested) {
            ProbeBridge.markRtLabDebugAutomation();
        }
        if (motionRequested) {
            pendingDebugMotion = requestedMotion;
            pendingDebugMotionId = requestedMotionId;
            pendingDebugMotionGraphics = motionGraphics;
        } else if (requestedCheckpoint >= 0) {
            pendingDebugCheckpoint = requestedCheckpoint;
            pendingDebugCapture = requestedCapture;
            pendingDebugReplay = false;
        } else if (requestedPractice >= 0) {
            pendingDebugCombatPractice = requestedPractice;
            pendingDebugCheckpoint = -1;
            pendingDebugCapture = false;
            pendingDebugReplay = false;
        } else if (requestedReplay) {
            pendingDebugReplay = true;
            pendingDebugCheckpoint = -1;
            pendingDebugCapture = false;
        }
        debugAutomationAutostart = intent.getBooleanExtra(EXTRA_DEBUG_AUTOSTART, false) ||
                requestedCheckpoint >= 0 || requestedPractice >= 0 || requestedReplay || motionRequested;
        if (debugAutomationAutostart) {
            Log.i(TAG, "Accepted debug automation intent: checkpoint=" + requestedCheckpoint +
                    " capture=" + requestedCapture + " replay=" + requestedReplay + " scale=" + requestedScale +
                    " gpuTiming=" + (gpuTimingEnabled ? "enabled" : "disabled") +
                    " requireRayQueryCompute=" + requireRayQueryCompute +
                    " rtLab=" + hasRtLabIntent);
        }
    }

    @SuppressLint("UnspecifiedRegisterReceiverFlag") // API 24-32 require the legacy overload.
    private void registerDebugRetryReceiver() {
        debugRetryReceiver = new BroadcastReceiver() {
            @Override
            public void onReceive(final Context context, final Intent intent) {
                if (intent == null || !DEBUG_RETRY_ACTION.equals(intent.getAction())) return;
                if (ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1 ||
                        ProbeBridge.getPlayerLifePhase() != PLAYER_DEAD) {
                    Log.w(TAG, "Rejected debug encounter-retry broadcast outside Dead state.");
                    return;
                }
                Log.i(TAG, "Accepted debug encounter-retry broadcast.");
                retryEncounter();
            }
        };
        final IntentFilter filter = new IntentFilter(DEBUG_RETRY_ACTION);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            registerReceiver(debugRetryReceiver, filter, Context.RECEIVER_EXPORTED);
        } else {
            registerReceiver(debugRetryReceiver, filter);
        }
    }

    private void restoreUiAfterDebugMotion() {
        debugMotionActive = false;
        debugCaptureUiSuppressed = false;
        ProbeBridge.drainPlatformEvents(); // discard muted scenario cues before ordinary UI resumes
        clearTouchState();
        menuButton.setVisibility(View.VISIBLE);
        firstMenu = false;
        showMainMenu(false);
    }

    private void suppressUiForDebugCapture() {
        retryPending = false;
        deathOverlayVisible = false;
        endingOverlayVisible = false;
        endingOverlayDismissed = true;
        debugCaptureUiSuppressed = true;
        developerOverlayVisible = false;
        menuVisible = false;
        diagnosticsVisible = false;
        benchmarkReportVisible = false;
        menuScrim.setVisibility(View.GONE);
        diagnosticsPanel.setVisibility(View.GONE);
        menuButton.setVisibility(View.GONE);
        attackButton.setVisibility(View.GONE);
        parryButton.setVisibility(View.GONE);
        if (dodgeButton != null) dodgeButton.setVisibility(View.GONE);
        if (runButton != null) runButton.setVisibility(View.GONE);
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        rtStatus.setVisibility(View.GONE);
        vitalityStatus.setVisibility(View.GONE);
        if(flaskPanel!=null)flaskPanel.setVisibility(View.GONE);
        developerOverlay.setVisibility(View.GONE);
        clearTouchState();
    }

    static float[] developmentCheckpointViewPose(final int checkpoint) {
        switch (checkpoint) {
            case 329:
            case 337: return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE ? new float[]{-0.14f, -0.11f} : null;
            case 347: return BuildConfig.BELLWETHER_RESIDENT_CANDIDATE &&
                    BuildConfig.BELLWETHER_COMBINED_RESIDENTS
                    ? new float[]{-0.14f, -0.11f} : null;
            case 349: return hasBellwetherWestRoundTrip() ? new float[]{-0.14f, -0.11f} : null;
            case 350: return new float[]{-.35f,.02f};
            case 351: return new float[]{1.08f,.08f};
            case 331:
            case 332:
            case 333: return new float[]{0.0f, -0.12f};
            case 334: return new float[]{-1.57f, -0.24f};
            case 341: return new float[]{1.76f, -0.21f};
            case 342:
            case 343: return new float[]{1.68f, -0.28f};
            case 335:
                return hasBellwetherRecordKeeper() ? new float[]{1.57079632679f, -0.07f} : null;
            case 344:
            case 345: return BuildConfig.BELLWETHER_ARTIFICER_CANDIDATE && !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? new float[]{1.64f, -0.32f} : null;
            case 346: return BuildConfig.BELLWETHER_SALVAGER_CANDIDATE && !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? new float[]{-0.08f, -0.17f} : null;
            case 348: return BuildConfig.BELLWETHER_RELIC_DEALER_CANDIDATE &&
                    !BuildConfig.BELLWETHER_COMBINED_RESIDENTS ? new float[]{-1.57079632679f, -0.14f} : null;
            case 192: return new float[]{3.1415927f, -0.05f};
            case 193: return new float[]{0.0f, -0.15f};
            case 194: return new float[]{1.57079632679f, -0.15f};
            case 195: return new float[]{3.14159265359f, -0.15f};
            case 196: return new float[]{-1.57079632679f, -0.15f};
            case 197: return new float[]{0.0f, -0.65f};
            case 198: return new float[]{0.0f, -0.15f};
            case 199: return new float[]{3.14159265359f, -0.15f};
            case 200: return new float[]{0.55f, -0.15f};
            case 201: return new float[]{-3.009f, -0.15f};
            case 202: return new float[]{1.914f, -0.15f};
            case 203: return new float[]{2.51f, -0.15f};
            case 226: return new float[]{2.32590073027f, -0.30f};
            case 227: return new float[]{-1.22777238637f, -0.30f};
            case 228: return new float[]{1.7246018366f, -0.15f};
            case 229: return new float[]{3.2953981634f, -0.15f};
            case 230: return new float[]{-1.57079632679f, .014f};
            case 231: return new float[]{1.57079632679f, .014f};
            case 232: return new float[]{2.57f, -.10f};
            case 233: return new float[]{-.57f, -.30f};
            case 234: case 235: case 236: case 237: case 238:
                return new float[]{-1.57079632679f, -.05f};
            case 204: return new float[]{-1.57079632679f, -0.35f};
            case 205: return new float[]{-1.57079632679f, -0.35f};
            case 206: return new float[]{-1.57079632679f, -0.35f};
            case 221: return new float[]{-1.57079632679f, -0.35f};
            case 222: return new float[]{-1.57079632679f, -0.35f};
            case 223: return new float[]{-2.068f, .28f};
            case 224: return new float[]{-2.781f, .18f};
            case 225: return new float[]{2.876f, .14f};
            case 207: return new float[]{1.57079632679f, -0.10f};
            case 208: return new float[]{1.57079632679f, -0.10f};
            case 210: return new float[]{2.35619449f, -.32f};
            case 211: return new float[]{2.35619449f, -.32f};
            case 212: return new float[]{1.57079632679f, -.32f};
            case 213: return new float[]{2.35619449f, -.32f};
            case 214: return new float[]{1.15f, .10f};
            case 215: return new float[]{.55f, .18f};
            case 216: return new float[]{-1.57079632679f, -.05f};
            case 217: return new float[]{-1.57079632679f, -.05f};
            case 218: return new float[]{-1.57079632679f, -.32f};
            case 219: return new float[]{-1.57079632679f, -.32f};
            case 220: return new float[]{1.57079632679f, -.32f};
            case 136: return new float[]{0.0f, -0.32f};
            case 137: return new float[]{0.0f, -0.05f};
            case 138: return new float[]{0.0f, -0.28f};
            case 139: return new float[]{0.0f, -0.28f};
            case 140: return new float[]{0.0f, 0.28f};
            case 141: return new float[]{0.0f, -0.32f};
            case 142:
            case 143:
            case 144: return new float[]{-1.5707963f, -0.30f};
            case 145: return new float[]{-1.5707963f, -0.32f};
            case 146: return new float[]{-1.5707963f, 0.28f};
            case 156: return new float[]{0.0f, 0.14f};
            case 157: return new float[]{0.06f, 0.14f};
            case 158: return new float[]{-1.5707963f, 0.14f};
            case 159: return new float[]{0.70f, -0.08f};
            case 160: return new float[]{-1.561293f, -0.04f};
            case 152: return new float[]{3.1415927f, 0.28f};
            case 161: return new float[]{3.1415927f, -0.32f};
            case 162: return new float[]{2.646f, -0.32f};
            case 163: return new float[]{3.637f, -0.32f};
            case 180: return new float[]{-1.5707963f, -0.16f};
            case 181: return new float[]{-1.5707963f, -0.10f};
            case 182: return new float[]{-1.18055f, -0.20f};
            case 183: return new float[]{-1.94055f, -0.32f};
            default: return null;
        }
    }

    private void applyCheckpointViewPose(final int checkpoint) {
        final float[] developmentPose = developmentCheckpointViewPose(checkpoint);
        if (developmentPose != null) {
            viewControls[0] = developmentPose[0];
            viewControls[1] = developmentPose[1];
            return;
        }
        switch (checkpoint) {
            case 0: viewControls[0] = 0.0f; viewControls[1] = -0.05f; break;
            case 1: viewControls[0] = 0.0f; viewControls[1] = 0.0f; break;
            case 2: viewControls[0] = 0.0f; viewControls[1] = -0.04f; break;
            case 3: viewControls[0] = -1.5707963f; viewControls[1] = -0.08f; break;
            case 4: viewControls[0] = 0.0f; viewControls[1] = 0.22f; break;
            case 5:
            case 6:
            case 7:
            case 8: viewControls[0] = -1.5707963f; viewControls[1] = -0.02f; break;
            case 9: viewControls[0] = -1.5707963f; viewControls[1] = 0.0f; break;
            case 10: viewControls[0] = 2.52f; viewControls[1] = 0.0f; break;
            case 11: viewControls[0] = 1.5707963f; viewControls[1] = 0.28f; break;
            case 12: viewControls[0] = 0.0f; viewControls[1] = 0.0f; break;
            default: break;
        }
    }

    private void initialiseAudio() {
        final AudioAttributes attributes = new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build();
        synchronized(loadedSounds){loadedSounds.clear();}
        soundPool = new SoundPool.Builder().setMaxStreams(5).setAudioAttributes(attributes).build();
        soundPool.setOnLoadCompleteListener((pool, soundId, status) -> {
            if(pool!=soundPool)return;
            if (status == 0) {
                synchronized (loadedSounds) {
                    loadedSounds.add(soundId);
                }
                Log.i(TAG, "SFX loaded: " + soundId);
            } else {
                Log.e(TAG, "SFX load failed for id " + soundId + " with status " + status);
            }
        });
        loadSound("ui_select", "audio/filmcow/ui_select.wav");
        loadSound("ui_back", "audio/filmcow/ui_back.wav");
        loadSound("menu_toggle", "audio/filmcow/menu_toggle.wav");
        loadSound("sword_swing_1", "audio/filmcow/sword_swing_1.wav");
        loadSound("sword_swing_2", "audio/filmcow/sword_swing_2.wav");
        loadSound("sword_hit_1", "audio/filmcow/sword_hit_1.wav");
        loadSound("sword_hit_2", "audio/filmcow/sword_hit_2.wav");
        loadSound("sword_draw", "audio/filmcow/equipment/sword_draw.wav");
        loadSound("sword_sheath", "audio/filmcow/equipment/sword_sheath.wav");
        loadSound("enemy_fall", "audio/filmcow/enemy_fall.wav");
        loadSound("player_step_1", "audio/filmcow/player_step_1.wav");
        loadSound("player_step_2", "audio/filmcow/player_step_2.wav");
        loadSound("water_wet_step_1", "audio/pixabay/water_wet_step_1_core.wav");
        loadSound("water_wet_step_2", "audio/pixabay/water_wet_step_2_core.wav");
        loadSound("water_wet_step_3", "audio/pixabay/water_wet_step_3_core.wav");
        loadSound("water_wet_step_4", "audio/pixabay/water_wet_step_4_core.wav");
        loadSound("water_stream_contact", "audio/pixabay/water_stream_contact_core.wav");
        loadSound("forest_night_owl", "audio/night-ambience/runtime/tawny_owl.wav");
        loadSound("forest_evening_cricket", "audio/night-ambience/runtime/evening_cricket.wav");
        loadSound("pond_frogs_crickets", "audio/night-ambience/runtime/pond_frogs_crickets.wav");
        loadSound("tomb_drip", "audio/chapter-local-ambience/runtime/tomb_drip.wav");
        loadSound("rope_contact", "audio/chapter-local-ambience/runtime/rope_contact.wav");
        loadSound("kit_boot_and_gravel", "audio/kit-ankle/runtime/boot_and_gravel.wav");
        loadSound("kit_steady_breath", "audio/kit-ankle/runtime/steady_breath.wav");
        loadSound("forest_leaf_rustle", "audio/forest-foliage/runtime/leaf_rustle.wav");
        loadSound("bellwether_hearth", "audio/bellwether-hearth/runtime/hearth_crackle.wav");
        loadSound("bellwether_pig_grunt", "audio/bellwether-stock/runtime/pig_grunt.wav");
        loadSound("bellwether_hen_cluck", "audio/bellwether-stock/runtime/hen_cluck.wav");
        loadSound("bellwether_waterwheel_creak", "audio/bellwether-mill/runtime/wheel_creak.wav");
        loadSound("skeleton_step_1", "audio/filmcow/skeleton_step_1.wav");
        loadSound("skeleton_step_2", "audio/filmcow/skeleton_step_2.wav");
        loadSound("skeleton_attack", "audio/filmcow/skeleton_attack.wav");
        loadSound("lich_charge", "audio/filmcow/lich_charge.wav");
        loadSound("lich_impact", "audio/filmcow/lich_impact.wav");
        loadSound("keeper_death", "audio/pixabay/keeper_death_core.wav");
        loadSound("lich_hurt", "audio/filmcow/lich_hurt.wav");
        loadSound("chest_unlock", "audio/pixabay/chest_unlock.wav");
        loadSound("chest_open", "audio/pixabay/chest_open.wav");
        loadSound("torch_extinguish", "audio/pixabay/torch_extinguish.wav");
        loadSound("keeper_i_sense_you", "audio/pixabay/keeper_i_sense_you.wav");
        loadSound("keeper_come_closer", "audio/pixabay/keeper_come_closer.wav");
        for (ChapterVoiceAssets.Asset asset : ChapterVoiceAssets.all()) {
            if (asset.line > 2) loadSound(asset.soundKey, asset.assetPath);
        }
        loadSound("skeleton_idle_rattle", "audio/pixabay/skeleton_idle_rattle.wav");
        loadSound("skeleton_falling_bones", "audio/pixabay/skeleton_falling_bones.wav");
        loadSound("menu_room", "audio/menu/menu_room.wav");
        loadSound("menu_chain", "audio/menu/menu_chain.wav");
        menuAmbience = new MenuAmbiencePlayback(new MenuAmbiencePlayback.Sink() {
            @Override public int start(String key, float gain, boolean looping) {
                final Integer id = sounds.get(key);
                if (soundPool == null || id == null) return 0;
                synchronized (loadedSounds) { if (!loadedSounds.contains(id)) return 0; }
                final int stream = soundPool.play(id, gain, gain, 2, looping ? -1 : 0, 1.0f);
                if (BuildConfig.DEBUG) Log.i("HordeMenuAmbience", "start key=" + key +
                        " stream=" + stream + " loop=" + looping + " gain=" + gain);
                return stream;
            }
            @Override public void gain(int stream, float gain) {
                if (soundPool != null) soundPool.setVolume(stream, gain, gain);
            }
            @Override public void stop(int stream) {
                if (soundPool != null) soundPool.stop(stream);
                if (BuildConfig.DEBUG) Log.i("HordeMenuAmbience", "stop stream=" + stream);
            }
        });
        initialisePrivateLichRevivalAudio();
        initialiseWaterfallLoop();
        if (BuildConfig.DEBUG) {
            menuAmbienceTuningPreferences = getSharedPreferences("horde_menu_ambience_tuning", MODE_PRIVATE);
            final String[] keys = {"room", "chain"};
            for (int i = 0; i < keys.length; ++i)
                menuAmbienceMix[i] = Math.max(0, Math.min(100, menuAmbienceTuningPreferences.getInt(keys[i], menuAmbienceMix[i])));
            menuAmbience.setMixPercent(menuAmbienceMix[0], menuAmbienceMix[1]);
        }
    }

    private final Runnable menuAmbienceFrame = new Runnable() {
        @Override public void run() {
            if (!resumed) return;
            if (!entryMenuEnabled) { stopMenuAmbience(); return; }
            updateMenuAmbience();
            handler.postDelayed(this, 40L);
        }
    };
    private void stopMenuAmbience() {
        if (menuAmbience != null) menuAmbience.stop();
        if (musicPlayback != null) musicPlayback.setAmbienceEligible(false);
    }
    private void updateMenuAmbience() {
        if (menuAmbience == null || musicPlayback == null) return;
        final boolean eligible = resumed && hasWindowFocus() && entryMenuEnabled &&
                !entryMenuFailed && !graphicsPreviewWanted && !diagnosticsVisible && !benchmarkRunning &&
                preferences.getBoolean("sfx_enabled", true) &&
                preferences.getInt("sfx_volume", 70) > 0 && surfaceRequestGeneration > 0;
        // Eligibility alone never starts sounds. The coherent native packet must
        // also name a successfully presented current entry scene.
        musicPlayback.setAmbienceEligible(eligible);
        long[] packet = null;
        if (eligible) {
            try { packet = ProbeBridge.getMenuAmbienceState(); }
            catch (RuntimeException | LinkageError unavailable) { /* Optional SFX stay silent. */ }
        }
        menuAmbience.update(packet, surfaceRequestGeneration, eligible, isMusicAudioFocusGranted(),
                clamp(preferences.getInt("sfx_volume", 70) / 100.0f, 0.0f, 1.0f));
    }

    private void initialiseWaterfallLoop() {
        waterfallPlayback = new HordeAmbiencePlayback(this, this::isMusicAudioFocusGranted);
        suspendAndResetWaterfall();
    }

    private boolean isMusicAudioFocusGranted() {
        final HordeMusicPlayback playback = musicPlayback;
        return playback != null && playback.isAudioFocusGranted();
    }

    private void suspendAndResetWaterfall() {
        if (waterfallPlayback != null)
            waterfallPlayback.setControl(true, 0.0f, 0.0f, delayedGameplayFeedbackGeneration);
    }

    private void updateWaterfallLoop() {
        if (!chapterAmbienceAudible()) stopChapterAmbience();
        if (!chapterSceneSfxAudible()) stopKitAnkleFoley();
        if (waterfallPlayback == null) return;
        final boolean audible = resumed && surfaceStarted && !menuVisible && !diagnosticsVisible &&
                !benchmarkRunning && preferences.getBoolean("sfx_enabled", true) &&
                ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) == 1;
        if (!audible) {
            suspendAndResetWaterfall();
            return;
        }

        final long packedStereoGains = ProbeBridge.getWaterfallStereoGains();
        final float leftScale = clamp(
                Float.intBitsToFloat((int) packedStereoGains), 0.0f, 1.0f);
        final float rightScale = clamp(
                Float.intBitsToFloat((int) (packedStereoGains >>> 32)), 0.0f, 1.0f);
        final float userGain = preferences.getInt("sfx_volume", 70) / 100.0f;
        waterfallPlayback.setControl(false,
                clamp(userGain * leftScale, 0.0f, 1.0f),
                clamp(userGain * rightScale, 0.0f, 1.0f), delayedGameplayFeedbackGeneration);
    }

    private void initialisePrivateLichRevivalAudio() {
        if(!(BuildConfig.PRIVATE_REVIVAL || BuildConfig.SHIPPING17_CONTENT) && !PrivateLichRevivalAudio.enabled(BuildConfig.DEBUG,getIntent()!=null &&
                getIntent().getBooleanExtra(PrivateLichRevivalAudio.INTENT_OPT_IN,false)))return;
        String error=PrivateLichRevivalAudio.validate(getFilesDir());
        if(error!=null){Log.e(TAG,error);return;}
        privateRevivalAudioGeneration=android.os.SystemClock.elapsedRealtimeNanos();
        ProbeBridge.setRevivalAudioReady(privateRevivalAudioGeneration,false);
        final int id=soundPool.load(PrivateLichRevivalAudio.file(getFilesDir()).getAbsolutePath(),1);
        privateRevivalSoundId=id;
        if(id==0){Log.e(TAG,"SoundPool rejected the verified private revival WAV.");return;}
        privateLichRevivalAudio=new PrivateLichRevivalAudio(new PrivateLichRevivalAudio.Sink() {
            public int start(float left,float right) {
                synchronized(loadedSounds){if(!loadedSounds.contains(id)){Log.e(TAG,"Private revival WAV is not ready.");return 0;}}
                return soundPool==null?0:soundPool.play(id,left,right,1,0,1.f);
            }
            public void gain(int stream,float left,float right){if(soundPool!=null)soundPool.setVolume(stream,left,right);}
            public void stop(int stream){if(soundPool!=null)soundPool.stop(stream);}
        });
    }
    private boolean privateRevivalAudible(int state) {
        return resumed && surfaceStarted && state==1 && hasWindowFocus() && isMusicAudioFocusGranted() &&
            !menuVisible && !campaignMenuVisible && !diagnosticsVisible && !graphicsVisible && !rtLabVisible &&
            !playtestReportVisible && !benchmarkRunning && !debugMotionActive && !deathOverlayVisible && !endingOverlayVisible &&
            preferences.getBoolean("sfx_enabled",true);
    }
    private float privateRevivalDuck() {
        try{return ProbeBridge.getSfxDialogueBedGain();}
        catch(RuntimeException | LinkageError unavailable){return 0.f;}
    }
    private void updatePrivateLichRevivalAudio(int state) {
        if((BuildConfig.PRIVATE_REVIVAL || BuildConfig.SHIPPING17_CONTENT) && privateRevivalAudioGeneration>0) {
            boolean ready; synchronized(loadedSounds){ready=soundPool!=null && privateRevivalSoundId!=0 && loadedSounds.contains(privateRevivalSoundId);}
            ProbeBridge.setRevivalAudioReady(privateRevivalAudioGeneration,ready);
        }
        if(privateLichRevivalAudio!=null)privateLichRevivalAudio.update(delayedGameplayFeedbackGeneration,
            privateRevivalAudible(state),preferences.getInt("sfx_volume",70)/100.f,privateRevivalDuck());
    }
    private void stopPrivateLichRevivalAudio(){if(privateLichRevivalAudio!=null)privateLichRevivalAudio.stop();}

    private void loadSound(final String key, final String assetPath) {
        int directSoundId = 0;
        try (AssetFileDescriptor descriptor = getAssets().openFd(assetPath)) {
            directSoundId = soundPool.load(descriptor, 1);
        } catch (IOException | RuntimeException unavailable) {
            // Compressed assets have no file descriptor. Keep the stream-copy
            // fallback for these and other direct-load failures.
        }
        if (directSoundId != 0) {
            sounds.put(key, directSoundId);
            return;
        }
        final File audioDirectory = new File(getCacheDir(), "alpha_sfx");
        final File stagedSound = new File(audioDirectory, key + ".wav");
        if (!audioDirectory.exists() && !audioDirectory.mkdirs()) {
            Log.e(TAG, "Could not create the SFX cache directory.");
            return;
        }
        try (InputStream source = getAssets().open(assetPath);
             FileOutputStream output = new FileOutputStream(stagedSound, false)) {
            final byte[] buffer = new byte[16 * 1024];
            int read;
            while ((read = source.read(buffer)) != -1) output.write(buffer, 0, read);
            final int soundId = soundPool.load(stagedSound.getAbsolutePath(), 1);
            if (soundId != 0) sounds.put(key, soundId);
            else Log.e(TAG, "SoundPool rejected " + assetPath);
        } catch (final Exception exception) {
            Log.e(TAG, "Failed to stage " + assetPath, exception);
        }
    }

    private boolean chapterAmbienceAudible() {
        return !chapterAmbienceDialogueActive && chapterSceneSfxAudible();
    }

    private boolean chapterSceneSfxAudible() {
        return resumed && surfaceStarted && hasWindowFocus() && isMusicAudioFocusGranted() &&
                !menuVisible && !campaignMenuVisible && !diagnosticsVisible && !graphicsVisible &&
                !rtLabVisible && !playtestReportVisible && !benchmarkRunning && !debugMotionActive &&
                !deathOverlayVisible && !endingOverlayVisible && preferences.getBoolean("sfx_enabled", true) &&
                preferences.getInt("sfx_volume", 70)>0;
    }

    private void stopChapterAmbience() {
        if (soundPool!=null && chapterAmbienceStream!=0) soundPool.stop(chapterAmbienceStream);
        chapterAmbienceStream=0;
    }

    private void stopKitAnkleFoley() {
        if (soundPool != null && kitAnkleStream != 0) soundPool.stop(kitAnkleStream);
        kitAnkleStream = 0;
    }

    private void playChapterAmbience(long packedStereoGains, String soundKey) {
        if (chapterAmbienceAudible())
            chapterAmbienceStream = replaceChapterOneShot(chapterAmbienceStream, packedStereoGains, soundKey);
    }

    private int replaceChapterOneShot(int stream, long packedStereoGains, String soundKey) {
        if (soundPool == null) return stream;
        final Integer id=sounds.get(soundKey);
        if (id==null) return stream;
        synchronized(loadedSounds) { if (!loadedSounds.contains(id)) return stream; }
        if (stream != 0) soundPool.stop(stream);
        final float gain=preferences.getInt("sfx_volume",70)/100.f;
        return soundPool.play(id,gain*clamp(Float.intBitsToFloat((int)packedStereoGains),0,1),
                gain*clamp(Float.intBitsToFloat((int)(packedStereoGains>>>32)),0,1),0,0,1.f);
    }

    private void playSound(final String key, final float mixGain) {
        playSound(key, mixGain, 1.0f, 1.0f);
    }

    private void playSpatialSound(final String key, final float mixGain, final long packedStereoGains) {
        final float left = clamp(Float.intBitsToFloat((int) packedStereoGains), 0.0f, 1.0f);
        final float right = clamp(Float.intBitsToFloat((int) (packedStereoGains >>> 32)), 0.0f, 1.0f);
        playSound(key, mixGain, left, right);
    }

    private static String wetFootstepSoundKey(final int variant) {
        switch (variant & 3) {
            case 0: return "water_wet_step_1";
            case 1: return "water_wet_step_2";
            case 2: return "water_wet_step_3";
            default: return "water_wet_step_4";
        }
    }

    private void playSpatialSound(final String key, final float mixGain,
            final long packedStereoGains, final long verticalMetadata) {
        // Y is diagnostic metadata only; playback still uses the established planar gains.
        playSpatialSound(key, mixGain, packedStereoGains);
        if (verticalProofFeedbackCheckpoint < 0 || verticalProofFeedbackDiagnosticCount >= 64) return;
        final float sourceY = Float.intBitsToFloat((int) verticalMetadata);
        final float listenerY = Float.intBitsToFloat((int) (verticalMetadata >>> 32));
        Log.i(TAG, "HORDE_VERTICAL_FEEDBACK checkpoint=" + verticalProofFeedbackCheckpoint +
                " sourceY=" + sourceY + " listenerY=" + listenerY);
        ++verticalProofFeedbackDiagnosticCount;
    }

    private void playSound(final String key, final float mixGain, final float leftScale, final float rightScale) {
        if (soundPool == null || !preferences.getBoolean("sfx_enabled", true)) return;
        final Integer soundId = sounds.get(key);
        if (soundId == null) return;
        synchronized (loadedSounds) {
            if (!loadedSounds.contains(soundId)) {
                Log.w(TAG, "SFX not ready: " + key);
                return;
            }
        }
        final float userGain = preferences.getInt("sfx_volume", 70) / 100.0f;
        final float leftGain = clamp(userGain * mixGain * leftScale, 0.0f, 1.0f);
        final float rightGain = clamp(userGain * mixGain * rightScale, 0.0f, 1.0f);
        final int streamId = soundPool.play(soundId, leftGain, rightGain, 1, 0, 1.0f);
        if (streamId == 0) Log.e(TAG, "SoundPool failed to play " + key);
    }

    private LinearLayout createPanel(final String title, final String eyebrow) {
        final TextView titleView = new TextView(this);
        titleView.setTextColor(HordeUiTokens.PARCHMENT);
        return createPanel(title, eyebrow, titleView);
    }

    private LinearLayout createPanel(final String title, final String eyebrow, final TextView titleView) {
        final LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(28), dp(24), dp(28), dp(28));
        final GradientDrawable background = new GradientDrawable();
        background.setColor(0xF2151719);
        background.setCornerRadius(dp(4));
        background.setStroke(dp(1), HordeUiTokens.BRASS);
        panel.setBackground(background);

        final TextView eyebrowView = new TextView(this);
        eyebrowView.setText(eyebrow);
        eyebrowView.setTextColor(HordeUiTokens.BRASS);
        eyebrowView.setTextSize(10);
        eyebrowView.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
        eyebrowView.setLetterSpacing(0.12f);
        panel.addView(eyebrowView, matchWrap());

        titleView.setText(title);
        titleView.setTextSize(22);
        titleView.setTypeface(Typeface.create(Typeface.SERIF, Typeface.BOLD));
        titleView.setPadding(0, dp(5), 0, dp(14));
        panel.addView(titleView, matchWrap());
        return panel;
    }

    private void attachPanel(final LinearLayout panel) {attachPanel(panel,520);}

    private void attachPanel(final LinearLayout panel,final int maximumWidthDp) {
        if(lookoutObjectiveVisible && panel!=lookoutObjectivePanel)invalidateLookoutObjective();
        if (entryMenuEnabled) ensureEntryMenuTargets(panel);
        menuScrim.setBackgroundColor(0xC7080706);
        final ScrollView scroller = new ScrollView(this);
        scroller.setFillViewport(false);
        scroller.addView(panel, new ScrollView.LayoutParams(ScrollView.LayoutParams.MATCH_PARENT, ScrollView.LayoutParams.WRAP_CONTENT));
        final int screenWidth = getResources().getDisplayMetrics().widthPixels;
        int left=dp(16),right=dp(16),top=dp(16),bottom=dp(16);
        final WindowInsets insets=menuScrim.getRootWindowInsets();
        if(insets!=null) {
            left=Math.max(left,insets.getStableInsetLeft()+dp(8)); right=Math.max(right,insets.getStableInsetRight()+dp(8));
            top=Math.max(top,insets.getStableInsetTop()+dp(8)); bottom=Math.max(bottom,insets.getStableInsetBottom()+dp(8));
            if(Build.VERSION.SDK_INT>=28 && insets.getDisplayCutout()!=null) {
                left=Math.max(left,insets.getDisplayCutout().getSafeInsetLeft()+dp(8));
                right=Math.max(right,insets.getDisplayCutout().getSafeInsetRight()+dp(8));
                top=Math.max(top,insets.getDisplayCutout().getSafeInsetTop()+dp(8));
                bottom=Math.max(bottom,insets.getDisplayCutout().getSafeInsetBottom()+dp(8));
            }
        }
        final FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(Math.min(dp(maximumWidthDp), Math.max(dp(48),screenWidth-left-right)), FrameLayout.LayoutParams.MATCH_PARENT);
        params.gravity = Gravity.CENTER_HORIZONTAL;
        params.setMargins(left,top,right,bottom);
        menuScrim.addView(scroller, params);
    }

    private void addBody(final LinearLayout panel, final String text) {
        final TextView body = new TextView(this);
        body.setText(text);
        body.setTextColor(HordeUiTokens.MUTED);
        body.setTextSize(13);
        body.setLineSpacing(0.0f, 1.15f);
        body.setPadding(0, 0, 0, dp(14));
        panel.addView(body, matchWrap());
    }

    private void addLinkedBody(final LinearLayout panel, final String text) {
        final TextView body = new TextView(this);
        body.setText(text);
        body.setTextColor(HordeUiTokens.MUTED);
        body.setLinkTextColor(HordeUiTokens.BRASS);
        body.setTextSize(13);
        body.setLineSpacing(0.0f, 1.15f);
        body.setPadding(0, 0, 0, dp(14));
        Linkify.addLinks(body, Linkify.WEB_URLS);
        body.setMovementMethod(LinkMovementMethod.getInstance());
        panel.addView(body, matchWrap());
    }

    private void addMenuButton(final LinearLayout panel, final String text, final Runnable action) {
        panel.addView(createMenuButton(text, action), menuButtonLayoutParams());
    }

    private void addMenuButtonRow(final LinearLayout panel,
                                  final String leftText, final Runnable leftAction,
                                  final String rightText, final Runnable rightAction) {
        if (getResources().getDisplayMetrics().widthPixels < getResources().getDisplayMetrics().heightPixels) {
            addMenuButton(panel, leftText, leftAction);
            addMenuButton(panel, rightText, rightAction);
            return;
        }
        final LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        final LinearLayout.LayoutParams left = new LinearLayout.LayoutParams(0, -2, 1.0f);
        final LinearLayout.LayoutParams right = new LinearLayout.LayoutParams(0, -2, 1.0f);
        right.leftMargin = dp(8);
        row.addView(createMenuButton(leftText, leftAction), left);
        row.addView(createMenuButton(rightText, rightAction), right);
        final LinearLayout.LayoutParams rowParams = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, -2);
        rowParams.topMargin = dp(7);
        panel.addView(row, rowParams);
    }

    private Button createMenuButton(final String text, final Runnable action) {
        final Button button = new Button(this);
        button.setText(text);
        button.setAllCaps(false);
        button.setSingleLine(false);
        button.setMaxLines(Integer.MAX_VALUE);
        button.setTextSize(15);
        button.setTypeface(Typeface.SANS_SERIF, Typeface.BOLD);
        button.setGravity(Gravity.CENTER_VERTICAL | Gravity.START);
        button.setPadding(dp(18), dp(12), dp(18), dp(12));
        styleActionButton(button, HordeUiTokens.SLATE, HordeUiTokens.PARCHMENT);
        button.setOnClickListener(view -> action.run());
        return button;
    }

    private LinearLayout.LayoutParams menuButtonLayoutParams() {
        final LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, -2);
        params.topMargin = dp(7);
        return params;
    }

    private interface IntSettingListener { void onChanged(int value); }

    private void addSlider(final LinearLayout panel, final String title, final int value, final int min, final int max, final IntSettingListener listener) {
        addSlider(panel, title, value, min, max, listener, number -> number);
    }
    private void addSlider(final LinearLayout panel, final String title, final int value, final int min, final int max,
                           final IntSettingListener listener, final java.util.function.IntUnaryOperator displayValue) {
        final TextView label = new TextView(this);
        label.setText(title + "  " + displayValue.applyAsInt(value) + "%");
        label.setTextColor(0xFFFFE5BA);
        label.setTextSize(15);
        label.setPadding(0, dp(8), 0, 0);
        panel.addView(label, matchWrap());
        final SeekBar slider = new SeekBar(this);
        slider.setTag("graphics-slider-" + title);
        slider.setMax(max - min);
        slider.setProgress(value - min);
        slider.setMinimumHeight(dp(48));
        slider.setContentDescription(title+", "+displayValue.applyAsInt(value)+"%");
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(final SeekBar seekBar, final int progress, final boolean fromUser) {
                final int current = displayValue.applyAsInt(progress + min);
                label.setText(title + "  " + current + "%");
                slider.setContentDescription(title+", "+current+"%");
                listener.onChanged(current);
            }
            @Override public void onStartTrackingTouch(final SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(final SeekBar seekBar) {}
        });
        panel.addView(slider, matchWrap());
    }

    private void addRtLabSlider(final LinearLayout panel, final String title, final int value,
                                final int min, final int max, final String suffix,
                                final IntSettingListener listener) {
        final TextView label = new TextView(this);
        label.setText(getString(R.string.rt_lab_slider_value, title, value, suffix));
        label.setTextColor(0xFFFFE5BA);
        label.setTextSize(15);
        label.setPadding(0, dp(8), 0, 0);
        panel.addView(label, matchWrap());
        final SeekBar slider = new SeekBar(this);
        slider.setMax(max - min);
        slider.setProgress(value - min);
        slider.setMinimumHeight(dp(48));
        slider.setContentDescription(title);
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(final SeekBar seekBar, final int progress, final boolean fromUser) {
                final int current = progress + min;
                label.setText(getString(R.string.rt_lab_slider_value, title, current, suffix));
                if (fromUser) listener.onChanged(current);
            }
            @Override public void onStartTrackingTouch(final SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(final SeekBar seekBar) {}
        });
        panel.addView(slider, matchWrap());
    }

    private void styleActionButton(final Button button, final int fill, final int text) {
        button.setBackground(HordeUiTokens.button(this,fill));
        button.setStateListAnimator(null);
        button.setTextColor(HordeUiTokens.label(text));
        button.setMinHeight(dp(48));
    }
    private void styleGameplayActionButton(final Button button, final int fill, final int text, final boolean circular) {
        final boolean combat=button.getId()==R.id.attack_button || button.getId()==R.id.parry_button;
        button.setBackground(new TouchButtonDrawable(fill,getResources().getDisplayMetrics().density,circular || combat,combat));
        if(combat)CombatActionControl.apply(button,button.getId()==R.id.attack_button);
        button.setStateListAnimator(null);
        button.setTextColor(HordeUiTokens.label(text));
        button.setMinHeight(dp(button.getId()==R.id.drink_flask_button?56:48));
        if(!circular && !combat && button.getId()!=R.id.interact_button && button.getId()!=R.id.drink_flask_button)
            button.setPadding(dp(6),0,dp(6),0);
    }
    private LinearLayout.LayoutParams matchWrap() {
        return new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
    }

    private void pushViewControls() {
        if(openingBenchmarkRecoveryRejected)return;
        final boolean analogue = canSendGameplayAction() && (viewControls[7] != 0 || viewControls[8] != 0);
        ProbeBridge.setViewControls(viewControls[0], viewControls[1], viewControls[2], viewControls[7], viewControls[8],
                false, analogue);
        pushGuardHold();
    }

    private void pushAttackHold() {
        final boolean allowed=canSendGameplayAction() && resumed && controllerHasFocusedWindow();
        if(!allowed)controllerInput.clearAttackHold();
        if(!allowed && !publishedAttackHeld)return;
        final int source=controllerMode?2:3;
        final boolean held=allowed && (controllerMode?controllerInput.attackHeld():swingTouch!=null && swingTouch.held());
        if(held==publishedAttackHeld && source==publishedAttackSource)return;
        ProbeBridge.setAttackHeld(held,source);publishedAttackHeld=held;publishedAttackSource=source;
    }

    private void pushGuardHold() {
        pushAttackHold();
        final boolean allowed = canSendGameplayAction() && resumed && controllerHasFocusedWindow();
        if (!allowed) {
            keyboardGuardHeld = false;
            parryTouchActive = false;
            parryTouchPointerId = -1;
            controllerInput.clearGuardHold();
            if (parryButton != null) parryButton.setPressed(false);
        }
        final boolean held = allowed && (parryTouchActive || keyboardGuardHeld || controllerInput.guardHeld());
        if (held == publishedGuardHeld) return;
        ProbeBridge.setGuardHeld(held);
        publishedGuardHeld = held;
    }

    private void configureGameplayActionButtons() {
        bindHealingFlaskHud();
        swingTouch = new PressActionButton(attackButton, this::canSendGameplayAction, () -> {
            clearRunIntent();
            ProbeBridge.requestAttack();
        },this::pushAttackHold);
        dodgeTouch = new PressActionButton(dodgeButton, this::canSendGameplayAction, () -> {
            clearRunIntent();
            ProbeBridge.requestDodge();
        });
        if (runButton != null) { runButton.setOnClickListener(null); runButton.setVisibility(View.GONE); }
        if (crouchButton != null) { crouchButton.setOnClickListener(null); crouchButton.setVisibility(View.GONE); }
        interactButton.setOnClickListener(view -> {
            if (menuVisible || diagnosticsVisible || deathOverlayVisible ||
                    endingOverlayVisible || ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1) return;
            ProbeBridge.requestInteract();
        });
        toggleHeldLightPoseButton.setOnClickListener(view -> {
            if (menuVisible || diagnosticsVisible || deathOverlayVisible ||
                    endingOverlayVisible || ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) != 1) return;
            ProbeBridge.requestToggleHeldLightPose();
        });
        parryButton.setOnClickListener(view -> {
            if (parryRequestedOnTouchDown) {
                parryRequestedOnTouchDown = false;
                return;
            }
            if (!canSendGameplayAction()) return;
            clearRunIntent();
            ProbeBridge.requestParry();
        });
        parryButton.setOnTouchListener((view, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (parryTouchActive) return true;
                    parryRequestedOnTouchDown = true;
                    if (canSendGameplayAction()) {
                        parryTouchActive = true;
                        parryTouchPointerId = event.getPointerId(event.getActionIndex());
                        view.setPressed(true);
                        clearRunIntent();
                        pushGuardHold();
                    }
                    return true;
                case MotionEvent.ACTION_POINTER_UP:
                    if (event.getPointerId(event.getActionIndex()) != parryTouchPointerId) return true;
                    // The owning finger released even when another finger remains down.
                case MotionEvent.ACTION_UP:
                    view.setPressed(false);
                    final boolean wasActive = parryTouchActive;
                    parryTouchActive = false;
                    parryTouchPointerId = -1;
                    pushGuardHold();
                    if (wasActive) view.performClick();
                    parryRequestedOnTouchDown = false;
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    parryTouchActive = false;
                    parryTouchPointerId = -1;
                    parryRequestedOnTouchDown = false;
                    view.setPressed(false);
                    pushGuardHold();
                    return true;
                default:
                    return true;
            }
        });
    }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        if (environmentSurveyMode) {
            if (event != null && event.getKeyCode() == KeyEvent.KEYCODE_BACK && event.getAction() == KeyEvent.ACTION_UP)
                finishEnvironmentSurvey(3);
            return true;
        }
        if(lookoutObjectiveVisible && event!=null && event.isFromSource(InputDevice.SOURCE_KEYBOARD) &&
                event.getKeyCode()==KeyEvent.KEYCODE_ESCAPE) {
            if(event.getAction()==KeyEvent.ACTION_UP)
                cancelLookoutObjective();
            return true;
        }
        if (!AndroidControllerInput.isControllerKey(event)) {
            if(event!=null && event.isFromSource(InputDevice.SOURCE_KEYBOARD) &&
               (event.getKeyCode()==KeyEvent.KEYCODE_H || event.getKeyCode()==KeyEvent.KEYCODE_J)) {
                final int bit=event.getKeyCode()==KeyEvent.KEYCODE_H?1:2;
                if(event.getAction()==KeyEvent.ACTION_UP && ((keyboardFlaskHeld|keyboardFlaskBlocked)&bit)!=0) {
                    keyboardFlaskHeld&=~bit;keyboardFlaskBlocked&=~bit;return true;
                }
                HealingFlaskUiState flask=readHealingFlaskState();
                if(flask!=null && flask.enabled && canSendGameplayAction()) {
                    if(event.getAction()==KeyEvent.ACTION_DOWN && event.getRepeatCount()==0 &&
                       ((keyboardFlaskHeld|keyboardFlaskBlocked)&bit)==0) {
                        keyboardFlaskHeld|=bit;requestHealingFlaskAction(bit==2);
                    }
                    return true;
                }
            }
            if (event != null && event.isFromSource(InputDevice.SOURCE_KEYBOARD) && event.getKeyCode() == KeyEvent.KEYCODE_Q) {
                if (event.getAction() == KeyEvent.ACTION_UP && (keyboardGuardHeld || canSendGameplayAction())) {
                    keyboardGuardHeld = false;
                    pushGuardHold();
                    return true;
                }
                if (event.getAction() == KeyEvent.ACTION_DOWN && canSendGameplayAction()) {
                    if (event.getRepeatCount() == 0) {
                        keyboardGuardHeld = true;
                        clearRunIntent();
                        pushGuardHold();
                    }
                    return true;
                }
            }
            if (event != null && event.getAction() == KeyEvent.ACTION_DOWN &&
                    event.getRepeatCount() == 0 && event.isFromSource(InputDevice.SOURCE_KEYBOARD))
                observeSubtitleInputMode(SUBTITLE_INPUT_KEYBOARD_MOUSE_CONTROLLER);
            return super.dispatchKeyEvent(event);
        }
        AndroidControllerInput.Result result=controllerInput.key(event,SystemClock.uptimeMillis());
        if (!result.handled) return super.dispatchKeyEvent(event);
        if (resumed && controllerHasFocusedWindow()) {
            handleControllerResult(result);
            handleControllerResult(controllerInput.navigation(SystemClock.uptimeMillis()));
        }
        else controllerInput.suspend(SystemClock.uptimeMillis());
        return true;
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (environmentSurveyMode) return true;
        if (isMouseSubtitleInput(event))
            observeSubtitleInputMode(SUBTITLE_INPUT_KEYBOARD_MOUSE_CONTROLLER);
        if (!AndroidControllerInput.isControllerMotion(event)) return super.dispatchGenericMotionEvent(event);
        AndroidControllerInput.Result result=controllerInput.motion(event,SystemClock.uptimeMillis());
        if (!result.handled) return super.dispatchGenericMotionEvent(event);
        if (resumed && controllerHasFocusedWindow()) {
            handleControllerResult(result);
            handleControllerResult(controllerInput.navigation(SystemClock.uptimeMillis()));
        }
        else controllerInput.suspend(SystemClock.uptimeMillis());
        return true;
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        if (environmentSurveyMode) return true;
        if (isMouseSubtitleInput(event))
            observeSubtitleInputMode(SUBTITLE_INPUT_KEYBOARD_MOUSE_CONTROLLER);
        else if (isTouchSubtitleInput(event)) observeSubtitleInputMode(SUBTITLE_INPUT_TOUCH);
        if (event.getActionMasked()==MotionEvent.ACTION_DOWN && controllerMode) {
            // Restore hit targets BEFORE this intentional first fallback down is dispatched.
            suspendControllerInput(true);
            clearTouchState();
            refreshControllerHud();
        }
        return super.dispatchTouchEvent(event);
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (environmentSurveyMode) return;
        logSurfaceLifecycle(focused ? "focusGain" : "focusLoss");
        controllerWindowFocused=focused;
        if (!focused) keyboardGuardHeld = false;
        currentControllerDialog();
        if (!focused) {
            if(lookoutObjectiveVisible)showMainMenu(false);
            stopChapterAmbience();
            stopKitAnkleFoley();
            stopPrivateLichRevivalAudio();
            clearRunIntent();
            clearCrouchIntent();
            stopMenuAmbience();
            suspendControllerInput(false);
            if(surfaceView!=null && interactButton!=null && toggleHeldLightPoseButton!=null)clearTouchGesture();
            if (controllerMode && controllerDialog==null && canSendGameplayAction()) showMainMenu(false);
        } else requestControllerFrame();
    }

    private AlertDialog currentControllerDialog() {
        for(int i=controllerDialogs.size()-1;i>=0;i--)if(!controllerDialogs.get(i).isShowing()) {
            controllerFocusedDialogs.remove(controllerDialogs.get(i));controllerDialogs.remove(i);
        }
        controllerDialog=controllerDialogs.isEmpty()?null:controllerDialogs.get(controllerDialogs.size()-1);
        return controllerDialog;
    }

    private boolean controllerHasFocusedWindow() {
        AlertDialog dialog=currentControllerDialog();
        return dialog==null ? controllerWindowFocused : controllerFocusedDialogs.contains(dialog);
    }

    private View controllerUiRoot() {
        currentControllerDialog();
        if (controllerDialog != null && controllerDialog.isShowing()) return controllerDialog.getWindow().getDecorView();
        if (diagnosticsVisible) return diagnosticsPanel;
        return menuVisible || deathOverlayVisible || endingOverlayVisible ? menuScrim : null;
    }

    private void installControllerDialog(AlertDialog dialog) {
        currentControllerDialog();
        controllerDialogs.remove(dialog);controllerDialogs.add(dialog);
        controllerDialog=dialog;
        final View decor=dialog.getWindow().getDecorView();
        if(decor.hasWindowFocus())controllerFocusedDialogs.add(dialog);
        decor.getViewTreeObserver().addOnWindowFocusChangeListener(focused -> {
            if(!controllerDialogs.contains(dialog))return;
            if(focused) {
                controllerFocusedDialogs.add(dialog);requestControllerFrame();
            } else {
                controllerFocusedDialogs.remove(dialog);suspendControllerInput(false);
            }
        });
        dialog.setOnKeyListener((owner,key,event) -> {
            if (!AndroidControllerInput.isControllerKey(event)) return false;
            AndroidControllerInput.Result result=controllerInput.key(event,SystemClock.uptimeMillis());
            if(result.handled && resumed && controllerHasFocusedWindow()) {
                handleControllerResult(result);
                handleControllerResult(controllerInput.navigation(SystemClock.uptimeMillis()));
            } else if(result.handled)controllerInput.suspend(SystemClock.uptimeMillis());
            return result.handled;
        });
        dialog.getWindow().getDecorView().setOnGenericMotionListener((view,event) -> {
            if (!AndroidControllerInput.isControllerMotion(event)) return false;
            AndroidControllerInput.Result result=controllerInput.motion(event,SystemClock.uptimeMillis());
            if(result.handled && resumed && controllerHasFocusedWindow()) {
                handleControllerResult(result);
                handleControllerResult(controllerInput.navigation(SystemClock.uptimeMillis()));
            } else if(result.handled)controllerInput.suspend(SystemClock.uptimeMillis());
            return result.handled;
        });
        if(controllerMode) ControllerNavigation.ensureFocus(dialog.getWindow().getDecorView());
        requestControllerFrame();
    }

    private void confirmControllerControl(View ui) {
        View focused=ControllerNavigation.ensureFocus(ui);
        if(!(focused instanceof Spinner)) { ControllerNavigation.confirm(ui); return; }
        final Spinner spinner=(Spinner)focused;
        final LinearLayout options=new LinearLayout(this); options.setOrientation(LinearLayout.VERTICAL);
        final ScrollView scroll=new ScrollView(this);scroll.addView(options);
        final AlertDialog dialog=new AlertDialog.Builder(this).setTitle(spinner.getContentDescription())
                .setView(scroll).setNegativeButton(R.string.back,null).create();
        Button selected=null;
        for(int i=0;i<spinner.getCount();i++) {
            final int index=i;
            Button option=createMenuButton(String.valueOf(spinner.getItemAtPosition(i)),() -> {
                spinner.setSelection(index); dialog.dismiss();
            });
            options.addView(option,menuButtonLayoutParams());
            if(i==spinner.getSelectedItemPosition())selected=option;
        }
        dialog.setOnDismissListener(ignored -> { if(spinner.isAttachedToWindow())spinner.requestFocus(); });
        dialog.show();installControllerDialog(dialog);
        if(selected!=null) {selected.setFocusableInTouchMode(true);selected.requestFocus();}
    }

    private void handleControllerResult(AndroidControllerInput.Result result) {
        if(result.meaningful && !controllerMode) {
            clearTouchGesture(controllerInput.crouchHeld());
            controllerMode=true;
            refreshControllerHud();
        }
        if (result.meaningful)
            observeSubtitleInputMode(SUBTITLE_INPUT_KEYBOARD_MOUSE_CONTROLLER);
        if(!controllerMode)return;
        View ui=controllerUiRoot();
        if(ui!=null) {
            controllerInput.clearGuardHold();
            pushGuardHold();
            controllerInput.clearCrouchHold(); // Menu/dialog presses require release before gameplay.
            ControllerNavigation.ensureFocus(ui);
            if ((result.actions & AndroidControllerInput.CANCEL)!=0 ||
                    (result.actions & AndroidControllerInput.PAUSE)!=0) {
                if (controllerDialog != null && controllerDialog == combatTeachingCardDialog) return;
                if(controllerDialog!=null && controllerDialog.isShowing())controllerDialog.cancel();
                else onBackPressed();
            } else {
                if(result.horizontal!=0 || result.vertical!=0) ControllerNavigation.navigate(ui,result.horizontal,result.vertical);
                if((result.actions & AndroidControllerInput.CONFIRM)!=0) confirmControllerControl(ui);
            }
        } else if((result.actions & AndroidControllerInput.PAUSE)!=0) onBackPressed();
        else if(canSendGameplayAction()) {
            viewControls[7]=controllerInput.moveStrafe(); viewControls[8]=controllerInput.moveForward();
            pushViewControls(); // A directional Dodge sees the same coherent axes publication.
            if((result.actions & (AndroidControllerInput.SWING | AndroidControllerInput.PARRY |
                    AndroidControllerInput.DODGE))!=0)clearRunIntent();
            if((result.actions & AndroidControllerInput.SWING)!=0)ProbeBridge.requestAttack();
            pushGuardHold(); // LT hold and its fresh edge publish coherently in JNI.
            if((result.actions & AndroidControllerInput.DODGE)!=0)ProbeBridge.requestDodge();
            if((result.actions & AndroidControllerInput.INTERACT)!=0)ProbeBridge.requestInteract();
            if((result.actions & AndroidControllerInput.LANTERN)!=0)ProbeBridge.requestToggleHeldLightPose();
            if((result.actions & AndroidControllerInput.DRINK_FLASK)!=0)requestHealingFlaskAction(false);
            if((result.actions & AndroidControllerInput.REST)!=0)requestHealingFlaskAction(true);
        }
        pushGuardHold();
        requestControllerFrame();
    }

    private void suspendControllerInput(boolean restoreTouch) {
        controllerInput.suspend(SystemClock.uptimeMillis());
        handler.removeCallbacks(controllerFrame); controllerFrameScheduled=false; controllerFrameTime=0;
        viewControls[7]=viewControls[8]=0;
        // No new command edges are generated by suspension or reconnection.
        if(surfaceView!=null)pushViewControls();
        if(restoreTouch) {
            ControllerNavigation.restoreTouchPolicy(controllerUiRoot());
            controllerMode=false;
        }
        if(restoreTouch)refreshControllerHud();
        if(controllerPrompt!=null)controllerPrompt.setVisibility(View.GONE);
    }

    private void requestControllerFrame() {
        if(!controllerMode || !resumed || controllerFrameScheduled || !controllerHasFocusedWindow())return;
        controllerFrameScheduled=true; handler.postDelayed(controllerFrame,16);
    }

    private final Runnable controllerFrame = new Runnable() {
        @Override public void run() {
            controllerFrameScheduled=false;
            if(!controllerMode || !resumed || !controllerHasFocusedWindow())return;
            final long now=SystemClock.uptimeMillis();
            final float dt=controllerFrameTime==0?0:Math.min(0.05f,Math.max(0,now-controllerFrameTime)*0.001f);
            controllerFrameTime=now;
            View ui=controllerUiRoot();
            if(ui!=null) {
                ControllerNavigation.ensureFocus(ui);
                handleControllerResult(controllerInput.navigation(now));
            } else if(canSendGameplayAction()) {
                final float sensitivity=preferences.getInt("look_sensitivity",100)/100.0f;
                final boolean changed=controllerInput.lookX()!=0 || controllerInput.lookY()!=0 ||
                        viewControls[7]!=controllerInput.moveStrafe() || viewControls[8]!=controllerInput.moveForward();
                viewControls[0]+=controllerInput.lookX()*2.3f*dt*sensitivity;
                viewControls[1]=clamp(viewControls[1]+controllerInput.lookY()*1.2f*dt*sensitivity,-0.32f,0.28f);
                viewControls[7]=controllerInput.moveStrafe(); viewControls[8]=controllerInput.moveForward();
                if(changed)pushViewControls();
            }
            requestControllerFrame();
        }
    };

    private void refreshControllerHud() {
        if(preferences==null)return;
        final boolean hud=preferences.getBoolean("show_hud",true);
        final boolean playing=canSendGameplayAction() && !debugCaptureUiSuppressed;
        final int actions=hud && playing && !controllerMode?View.VISIBLE:View.GONE;
        for(Button button:new Button[]{attackButton,parryButton,dodgeButton})if(button!=null)button.setVisibility(actions);
        if(runButton!=null)runButton.setVisibility(View.GONE);
        if(crouchButton!=null)crouchButton.setVisibility(View.GONE);
        if(menuButton!=null)menuButton.setVisibility(hud && playing && !controllerMode?View.VISIBLE:View.GONE);
        if(vitalityStatus!=null)vitalityStatus.setVisibility(hud && playing && lastPlayerLifePhase==PLAYER_ALIVE?View.VISIBLE:View.GONE);
        if(interactButton!=null && toggleHeldLightPoseButton!=null)updateContextualControls(hud && playing);
    }

    private void updateControllerPrompt(String interactText,boolean interactEnabled,boolean raise,boolean lower) {
        if(controllerPrompt==null || !controllerMode)return;
        // Timed teaching has its own owner. This footer contains nearby actions only.
        String prompt="";
        if(!interactText.isEmpty())prompt+=(interactEnabled?"A: ":"")+interactText;
        if(raise || lower)prompt+="\nY: "+getString(raise?R.string.raise_lantern:R.string.lower_lantern);
        prompt=prompt.trim();
        controllerPrompt.setText(prompt); controllerPrompt.setContentDescription(prompt);
        controllerPrompt.setVisibility(prompt.isEmpty()?View.GONE:View.VISIBLE);
    }

    private void showRaiseLanternObjective(int contextualState) {
        if (controllerPrompt == null ||
                (contextualState & (CONTEXTUAL_RAISE_OBJECTIVE | CONTEXTUAL_RERAISE_OBJECTIVE)) == 0) return;
        final int label = (contextualState & CONTEXTUAL_RERAISE_OBJECTIVE) != 0 ? R.string.reraise_lantern_prompt :
                controllerMode ? R.string.raise_lantern_controller_prompt :
                latestSubtitleInputMode == SUBTITLE_INPUT_TOUCH ? R.string.raise_lantern_touch_prompt :
                R.string.raise_lantern_keyboard_prompt;
        String prompt = controllerMode && controllerPrompt.getVisibility() == View.VISIBLE
                ? controllerPrompt.getText().toString() + "\n" : "";
        prompt += getString(label);
        controllerPrompt.setText(prompt);
        controllerPrompt.setContentDescription(prompt);
        controllerPrompt.setVisibility(View.VISIBLE);
        positionContextualPrompt(!controllerMode);
    }

    private void positionContextualPrompt(boolean aboveTouchControls) {
        if (controllerPrompt == null) return;
        FrameLayout.LayoutParams params=(FrameLayout.LayoutParams)controllerPrompt.getLayoutParams();
        int bottom=dp(16)+HudSafeArea.read(findViewById(R.id.root)).bottom;
        if (aboveTouchControls) for (View control:new View[]{attackButton,parryButton,dodgeButton,
                interactButton,toggleHeldLightPoseButton}) {
            if (control==null || control.getVisibility()!=View.VISIBLE) continue;
            FrameLayout.LayoutParams target=(FrameLayout.LayoutParams)control.getLayoutParams();
            bottom=Math.max(bottom,target.bottomMargin+Math.max(0,target.height)+dp(8));
        }
        if(params.bottomMargin!=bottom) {params.bottomMargin=bottom;controllerPrompt.setLayoutParams(params);}
    }

    private void updateLanternPoseControl(int state) {
        final boolean raise = (state & CONTEXTUAL_RAISE) != 0;
        final boolean lower = (state & CONTEXTUAL_LOWER) != 0;
        if (!raise && !lower) { toggleHeldLightPoseButton.setVisibility(View.GONE); return; }
        LanternPoseControl.apply(toggleHeldLightPoseButton, lower,
                getString(raise ? R.string.raise_lantern : R.string.lower_lantern));
        toggleHeldLightPoseButton.setVisibility(controllerMode ? View.GONE : View.VISIBLE);
    }

    private void bindHealingFlaskHud() {
        flaskPanel=findViewById(R.id.flask_panel);
        flaskStatus=findViewById(R.id.flask_status);flaskHint=findViewById(R.id.flask_hint);
        flaskTouchActions=findViewById(R.id.flask_touch_actions);
        drinkFlaskButton=findViewById(R.id.drink_flask_button);restButton=findViewById(R.id.rest_button);
        if(drinkFlaskButton!=null) {
            FlaskDrinkControl.apply(drinkFlaskButton);
            drinkFlaskButton.setOnClickListener(view -> requestHealingFlaskAction(false));
        }
        if(restButton!=null)restButton.setOnClickListener(view -> requestHealingFlaskAction(true));
        if(flaskPanel!=null && !flaskLayoutListenerInstalled) {
            flaskLayoutListenerInstalled=true;
            flaskPanel.addOnLayoutChangeListener((view,l,t,r,b,oldL,oldT,oldR,oldB) -> {
                positionFlaskTeachingPrompt();reflowChapterDialoguePlacement();
            });
        }
    }

    private void positionFlaskTeachingPrompt() {
        if(combatTeachingPrompt==null)return;
        FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)combatTeachingPrompt.getLayoutParams();
        int top=dp(148);
        if(flaskPanel!=null && flaskPanel.getVisibility()==View.VISIBLE)
            top=Math.max(top,flaskPanel.getBottom()+dp(8));
        if(p.topMargin!=top) {p.topMargin=top;combatTeachingPrompt.setLayoutParams(p);}
    }

    private void updateHealingFlaskHud(boolean controlsAllowed) {
        if(flaskPanel==null)return;
        final HealingFlaskUiState flask=controlsAllowed?readHealingFlaskState():null;
        if(flask==null || !flask.enabled) {
            flaskPanel.setVisibility(View.GONE);positionFlaskTeachingPrompt();return;
        }
        final boolean touch=!controllerMode && latestSubtitleInputMode==SUBTITLE_INPUT_TOUCH;
        final long now=SystemClock.uptimeMillis();
        final boolean quiet=(combatTeachingPrompt==null || combatTeachingPrompt.getVisibility()!=View.VISIBLE) &&
                (chapterSubtitlePanel==null || chapterSubtitlePanel.getVisibility()!=View.VISIBLE) &&
                (keeperRevealTitle==null || keeperRevealTitle.getVisibility()!=View.VISIBLE);
        // Lessons/notices are transient presentation, never resource ownership or a saved entitlement.
        if(flaskPreviousCapacity>0 && flask.capacity>flaskPreviousCapacity)
            showBriefFlaskHint(R.string.flask_upgrade_lesson,now);
        else if(flaskPreviousAction==2 && flask.action==0 && flask.charges>flaskPreviousCharges)
            showBriefFlaskHint(R.string.flask_refilled_hint,now);
        else if(flask.hint!=flaskPreviousHint && (flask.hint==2 || flask.hint==5))
            showBriefFlaskHint(flaskHintResource(flask),now);
        flaskPreviousCapacity=flask.capacity;flaskPreviousCharges=flask.charges;
        flaskPreviousAction=flask.action;flaskPreviousHint=flask.hint;
        if(quiet && !flaskPickupLessonShown && (ProbeBridge.getContextualControlState()&CONTEXTUAL_FLASK_UPGRADE)!=0) {
            flaskPickupLessonShown=true;showBriefFlaskHint(R.string.flask_pickup_lesson,now);
        } else if(quiet && now>=flaskLessonUntil && !flaskFirstLessonShown) {
            flaskFirstLessonShown=true;showBriefFlaskHint(R.string.flask_first_lesson,now);
        }
        final String charges=flask.charges+"/"+flask.capacity;
        String status=charges;
        if(!touch)status+=controllerMode?"\nD-pad \u2191":" H";
        if(!touch && flask.nearbyRestAnchor!=0)status+=controllerMode?"\nD-pad \u2193 Rest":"\nJ Rest";
        if(!android.text.TextUtils.equals(flaskStatus.getText(),status))flaskStatus.setText(status);
        final String resourceDescription=flask.empty()?getString(R.string.flask_empty,flask.capacity):
                getString(flask.full()?R.string.flask_full:R.string.flask_charges,flask.charges,flask.capacity);
        final int reason=flaskHintResource(flask);
        final String actionDescription=getString(R.string.flask_drink)+". "+resourceDescription+
                (reason==0?"":". "+getString(reason));
        if(touch) {
            // One bottle only: the Drink target is also its charge gauge.
            FlaskDrinkControl.apply(drinkFlaskButton,flask.charges,flask.capacity);
            if(flaskStatus.getCompoundDrawables()[0]!=null)flaskStatus.setCompoundDrawables(null,null,null,null);
            flaskStatus.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            flaskStatus.setContentDescription(null);
        } else {
            FlaskDrinkControl.applyGauge(flaskStatus,flask.charges,flask.capacity,24);
            flaskStatus.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
            flaskStatus.setContentDescription(actionDescription+". "+getString(controllerMode?
                    R.string.flask_controller_guidance:R.string.flask_keyboard_guidance)+
                    (flask.nearbyRestAnchor==0?"":". "+getString(controllerMode?
                            R.string.flask_rest_controller_guidance:R.string.flask_rest_keyboard_guidance)));
        }
        String hint="";
        if(flask.hint==4 || flask.action!=0)hint=reason==0?"":getString(reason);
        else if(flask.hint==5 && now<flaskLessonUntil)hint=getString(flaskLessonResource);
        else if(flask.hearthNearby())
            hint=getString(flask.allows(true)?R.string.flask_rest_touch_guidance:R.string.flask_hearth_rest_wait);
        else if(flask.nearbyRestAnchor!=0 && !flask.allows(true))hint=getString(R.string.flask_rest_wait_hint);
        else if(now<flaskLessonUntil && (quiet || flask.hint==5))hint=getString(flaskLessonResource);
        if(!android.text.TextUtils.equals(flaskHint.getText(),hint))flaskHint.setText(hint);
        flaskHint.setContentDescription(hint);flaskHint.setVisibility(hint.isEmpty()?View.GONE:View.VISIBLE);
        flaskTouchActions.setVisibility(View.VISIBLE);
        drinkFlaskButton.setVisibility(touch?View.VISIBLE:View.GONE);
        drinkFlaskButton.setEnabled(flask.allows(false));drinkFlaskButton.setContentDescription(actionDescription);
        restButton.setVisibility(touch && flask.nearbyRestAnchor!=0?View.VISIBLE:View.GONE);
        restButton.setEnabled(flask.allows(true));
        final String restLabel=getString(flask.hearthNearby()?R.string.flask_hearth_rest_action:R.string.flask_rest);
        if(!android.text.TextUtils.equals(restButton.getText(),restLabel))restButton.setText(restLabel);
        restButton.setContentDescription(getString(flask.hearthNearby()?R.string.flask_hearth_rest:R.string.flask_rest)+
                ". "+getString(flask.restAnchor!=0?R.string.flask_rest_touch_guidance:
                        flask.hearthNearby()?R.string.flask_hearth_rest_wait:R.string.flask_rest_wait_hint));
        flaskPanel.setVisibility(View.VISIBLE);layoutHealingFlaskHud();positionFlaskTeachingPrompt();
    }

    private void showBriefFlaskHint(int resource,long now) {
        flaskLessonResource=resource;flaskLessonUntil=now+4500;
    }

    private static int flaskHintResource(HealingFlaskUiState state) {
        switch(state.hint) {
            case 1:return R.string.flask_health_full_hint;
            case 2:return state.hearthNearby()?R.string.flask_hearth_rest:R.string.flask_empty_hint;
            case 3:return R.string.flask_still_hint;
            case 4:return R.string.flask_returning_hint;
            case 5:return R.string.flask_interrupted_hint;
            case 6:return R.string.flask_drinking_hint;
            case 7:return R.string.flask_resting_hint;
            default:return state.empty()?R.string.flask_empty_hint:0;
        }
    }

    private HealingFlaskUiState readHealingFlaskState() {
        try {return HealingFlaskUiState.decode(ProbeBridge.getHealingFlaskState(),surfaceRequestGeneration);}
        catch(RuntimeException | LinkageError unavailable) {return null;}
    }
    private void requestHealingFlaskAction(boolean rest) {
        if(!resumed || !controllerHasFocusedWindow() || !canSendGameplayAction())return;
        final HealingFlaskUiState state=readHealingFlaskState();
        if(state==null)return;
        if(!state.allows(rest)) {
            int reason=rest?(state.hearthNearby()?R.string.flask_hearth_rest_wait:R.string.flask_rest_wait_hint):flaskHintResource(state);
            if(reason!=0) {showBriefFlaskHint(reason,SystemClock.uptimeMillis());updateHealingFlaskHud(true);}
            return;
        }
        if(rest)ProbeBridge.requestRest();else ProbeBridge.requestDrinkFlask();
    }

    private boolean canSendGameplayAction() {
        return !menuVisible && !diagnosticsVisible && !deathOverlayVisible && !endingOverlayVisible &&
                !benchmarkRunning && combatTeachingCardToken == 0 &&
                ProbeBridge.getSurfaceRuntimeState(surfaceRequestGeneration) == 1;
    }
    private void clearTouchState() {
        keyboardFlaskBlocked|=keyboardFlaskHeld;keyboardFlaskHeld=0;
        keyboardGuardHeld = false;
        parryTouchActive = false;
        parryTouchPointerId = -1;
        suspendControllerInput(false);
        clearTouchGesture();
        requestControllerFrame();
    }

    private void clearTouchGesture() {
        clearTouchGesture(false);
    }

    private void clearTouchGesture(boolean preserveFreshControllerHold) {
        if (swingTouch != null) swingTouch.cancel();
        if (dodgeTouch != null) dodgeTouch.cancel();
        clearRunIntent();
        TouchControlState.clear(activePointers, viewControls);
        clearCrouchIntent(preserveFreshControllerHold);
        parryTouchActive = false;
        parryTouchPointerId = -1;
        parryRequestedOnTouchDown = false;
        if (parryButton != null) parryButton.setPressed(false);
        pushViewControls();
        updateContextualControls(false);
    }

    private void logDebugContextualControls(boolean allowed, int bits) {
        if (!BuildConfig.DEBUG) return;
        final int gates = (allowed ? 1 : 0) | (controllerMode ? 2 : 0) |
                (menuVisible ? 4 : 0) | (diagnosticsVisible ? 8 : 0) |
                (deathOverlayVisible ? 16 : 0) | (endingOverlayVisible ? 32 : 0) |
                (benchmarkRunning ? 64 : 0) | (debugCaptureUiSuppressed ? 128 : 0);
        if (debugContextualGeneration == surfaceRequestGeneration &&
                debugContextualBits == bits && debugContextualGates == gates) return;
        Log.i("HordeContextualHud", "generation=" + surfaceRequestGeneration +
                " allowed=" + allowed + " bits=" + bits + " gates=" + gates);
        debugContextualGeneration = surfaceRequestGeneration;
        debugContextualBits = bits;
        debugContextualGates = gates;
    }

    static int contextualInteractLabel(final int state) {
        if ((state & CONTEXTUAL_RESCUE_MODE) != 0) return 0; // Separate rope labels retain priority.
        if ((state & CONTEXTUAL_FLASK_UPGRADE) != 0) return R.string.take_flask_upgrade;
        switch ((state >> CONTEXTUAL_TAVERN_DOOR_SHIFT) & CONTEXTUAL_TAVERN_DOOR_MASK) {
            case 1: return R.string.open_tavern_door;
            case 2: return R.string.close_tavern_door;
            default: break;
        }
        if ((state & CONTEXTUAL_TAVERN_TALK) != 0) return R.string.talk_to_kit;
        if ((state & CONTEXTUAL_TAVERN_DIRECTIONS) != 0) return R.string.directions;
        switch ((state >> CONTEXTUAL_ARCHIVE_SHIFT) & CONTEXTUAL_ARCHIVE_MASK) {
            case 1: return R.string.inspect_archive;
            case 2: return R.string.open_lower_stone;
            case 3: return R.string.listen_to_lantern;
            case 4: return R.string.recall_lantern_words;
            case 5: return R.string.take_road_register;
            case 6: return R.string.restore_shrine_binding;
            case CONTEXTUAL_MILL_TAG:
                final int detail = (state >>> 25) & 63;
                switch (detail) {
                    case 0: return (state & CONTEXTUAL_INTERACT) != 0 ? R.string.take_clean_rag : 0;
                    case 1: return R.string.inspect_mill_gearing;
                    case 2: return R.string.take_spare_bearing;
                    case 3: return R.string.check_mill_bearing_fit;
                    case 4: return R.string.start_rig_leak_test;
                    case 5: return R.string.confirm_rig_seal;
                    case 6: return R.string.rig_leak_test_in_progress;
                    case 7: return R.string.rig_leak_test_return_to_dry;
                    case 8: return R.string.seat_mill_bearing;
                    case 9: return R.string.turn_mill_drive;
                    case 10: return R.string.take_breathing_rig;
                    case 11: return R.string.mill_drive_turning;
                    case 12: return R.string.salvager_start_shore_practice;
                    case 13: return R.string.salvager_report_shore_practice;
                    case 14: return R.string.salvager_recall_shore_practice;
                    case 15: return R.string.salvager_find_dry_mark;
                    case 16: return R.string.salvager_enter_shallows;
                    case 17: return R.string.rig_leak_test_return_to_dry;
                    case 18: return R.string.salvager_report_back;
                    case 19: return R.string.salvager_recover_breath;
                    case 52: return R.string.ask_relic_dealer_trade;
                    case 63: return (state & CONTEXTUAL_INTERACT) != 0 ? R.string.pass_the_rag : 0;
                    default:
                        if (detail == 53) return R.string.take_ordinary_silver;
                        if (detail == 54) return (state & CONTEXTUAL_INTERACT) != 0 ? R.string.talk_to_relic_dealer : 0;
                        if (detail >= 55 && detail <= 62) return R.string.sell_ordinary_silver;
                        if (detail >= 20 && detail <= 35) return R.string.salvager_enter_shallows_timed;
                        if (detail >= 36 && detail <= 51) return R.string.salvager_retreat_timed;
                        return 0;
                }
            default: break;
        }
        if ((state & CONTEXTUAL_BELLWETHER_OPTIONAL_ACTION) != 0) {
            switch ((state >>> 25) & 7) {
                case 0: return (state & (1 << 28)) != 0 ? R.string.talk_to_resident : R.string.talk_through_grate;
                case 1: return R.string.take_mill_tally;
                case 2: return R.string.sell_mill_tally;
                case 3: return R.string.record_mill_tally_claim;
                case 4: return R.string.recover_mill_tally;
                case 5: return R.string.return_mill_tally;
                case 6: return R.string.ask_kit_about_treasure;
                case 7:
                    if ((state & CONTEXTUAL_LOCAL_READING_OPEN) != 0) return R.string.finish_reading_fingerpost;
                    return (state & CONTEXTUAL_STOCK_LEDGER) != 0 ? R.string.read_stock_ledger : R.string.read_fingerpost;
                default: return 0;
            }
        }
        if (lanternFittingPrice(state) != 0) return R.string.fit_lantern_hinge;
        final int keeperAction = ((state >> CONTEXTUAL_RECORD_KEEPER_SHIFT) & CONTEXTUAL_RECORD_KEEPER_MASK) |
                ((state & CONTEXTUAL_RECORD_KEEPER_EXTENDED) != 0 ? 4 : 0);
        switch (keeperAction) {
            case 1: return R.string.show_road_mark;
            case 2: return R.string.show_road_register;
            case 3: return R.string.recall_expedition_routes;
            case 4: return R.string.collect_register_reward;
            case 5: return R.string.learn_air_ward;
            default: break;
        }
        switch ((state & CHEST_PROMPT_MASK) >> CHEST_PROMPT_SHIFT) {
            case CHEST_PROMPT_LOCKED: return R.string.chest_locked_until_lich_defeated;
            case CHEST_PROMPT_OPEN: return R.string.open_chest;
            case CHEST_PROMPT_OPENING: return R.string.chest_opening;
            case CHEST_PROMPT_CLAIM: return R.string.take_lantern;
            case CHEST_PROMPT_UNLOCKING: return R.string.chest_unlocking;
            default: return 0;
        }
    }

    static int contextualRiverSeconds(final int state) {
        if (((state >> CONTEXTUAL_ARCHIVE_SHIFT) & CONTEXTUAL_ARCHIVE_MASK) != CONTEXTUAL_MILL_TAG) return 0;
        final int detail = (state >>> 25) & 63;
        if (detail >= 20 && detail <= 35) return detail - 19;
        if (detail >= 36 && detail <= 51) return detail - 35;
        return 0;
    }

    static int contextualOrdinarySilverPrice(final int state) {
        final int detail = (state >>> 25) & 63;
        return detail >= 55 && detail <= 62 ? detail - 54 : 0;
    }

    static String contextualInteractText(final Context context, final int state) {
        final int label = contextualInteractLabel(state);
        if (label == 0) return "";
        if (label == R.string.talk_to_kit) {
            switch ((state >>> 25) & 3) {
                case 1: return context.getString(R.string.talk_to_kit_left);
                case 2: return context.getString(R.string.talk_to_kit_right);
                case 3: return context.getString(R.string.talk_to_kit_behind);
                default: return context.getString(label);
            }
        }
        if (label == R.string.sell_mill_tally)
            return context.getString(label, (state >>> 28) & 7);
        if (label == R.string.fit_lantern_hinge)
            return context.getString(label, lanternFittingPrice(state));
        if (label == R.string.salvager_enter_shallows_timed ||
                label == R.string.salvager_retreat_timed)
            return context.getString(label, contextualRiverSeconds(state));
        if (label == R.string.sell_ordinary_silver)
            return context.getString(label, contextualOrdinarySilverPrice(state));
        return context.getString(label);
    }

    static int lanternFittingPrice(int state) {
        return (state & CONTEXTUAL_BELLWETHER_OPTIONAL_ACTION) != 0 ||
                ((state >> CONTEXTUAL_ARCHIVE_SHIFT) & CONTEXTUAL_ARCHIVE_MASK) == CONTEXTUAL_MILL_TAG
                ? 0 : (state >>> 25) & 63;
    }

    private void updateContextualControls(final boolean controlsAllowed) {
        updateHealingFlaskHud(controlsAllowed);
        if (controllerPrompt != null) controllerPrompt.setVisibility(View.GONE);
        if (!controlsAllowed) {
            positionContextualPrompt(false);
            logDebugContextualControls(false, -1);
            if (crouchButton != null) crouchButton.setVisibility(View.GONE);
            interactButton.setVisibility(View.GONE);
            toggleHeldLightPoseButton.setVisibility(View.GONE);
            return;
        }
        final int contextualState = ProbeBridge.getContextualControlState();
        if (controllerMode || (contextualState & (CONTEXTUAL_RAISE_OBJECTIVE | CONTEXTUAL_RERAISE_OBJECTIVE)) == 0)
            positionContextualPrompt(false);
        logDebugContextualControls(true, contextualState);
        final boolean traversalOwned = (contextualState & CONTEXTUAL_RESCUE_MODE) != 0 &&
                ((contextualState & RESCUE_PROMPT_MASK) >> RESCUE_PROMPT_SHIFT) == 4;
        if (traversalOwned && !crouchTraversalOwned) clearCrouchIntent();
        crouchTraversalOwned = traversalOwned;
        if (crouchButton != null) crouchButton.setVisibility(View.GONE);
        if ((contextualState & CONTEXTUAL_RESCUE_MODE) != 0) {
            final int rescuePrompt = (contextualState & RESCUE_PROMPT_MASK) >> RESCUE_PROMPT_SHIFT;
            final String label;
            switch (rescuePrompt) {
                case 1: label = "Climb rescue rope"; break;
                case 2: label = "Descend rescue rope"; break;
                case 3: label = "Preparing rescue route…"; break;
                case 4: label = "Traversing rescue rope…"; break;
                default: label = ""; break;
            }
            final boolean enabled = (contextualState & CONTEXTUAL_INTERACT) != 0;
            if (label.isEmpty()) {
                interactButton.setVisibility(View.GONE);
            } else {
                interactButton.setText(label);
                interactButton.setContentDescription(label);
                interactButton.setEnabled(enabled);
                interactButton.setVisibility(controllerMode ? View.GONE : View.VISIBLE);
            }
            if (controllerPrompt != null) {
                if (controllerMode) {
                    final String prompt = label.isEmpty() ? "" : (enabled ? "A: " : "") + label;
                    controllerPrompt.setText(prompt);
                    controllerPrompt.setContentDescription(prompt);
                    controllerPrompt.setVisibility(prompt.isEmpty() ? View.GONE : View.VISIBLE);
                } else {
                    controllerPrompt.setVisibility(View.GONE);
                }
            }
            updateLanternPoseControl(contextualState);
            showRaiseLanternObjective(contextualState);
            return;
        }
        final boolean interactEnabled = (contextualState & CONTEXTUAL_INTERACT) != 0;
        final String interactText = contextualInteractText(this, contextualState);
        if (interactText.isEmpty()) {
            interactButton.setVisibility(View.GONE);
        } else {
            interactButton.setText(interactText);
            interactButton.setContentDescription(interactText);
            interactButton.setEnabled(interactEnabled);
            interactButton.setVisibility(controllerMode ? View.GONE : View.VISIBLE);
        }
        final boolean showRaise = (contextualState & CONTEXTUAL_RAISE) != 0;
        final boolean showLower = (contextualState & CONTEXTUAL_LOWER) != 0;
        updateControllerPrompt(interactText, interactEnabled,
                showRaise && (contextualState & CONTEXTUAL_RAISE_OBJECTIVE) == 0, showLower);
        updateLanternPoseControl(contextualState);
        showRaiseLanternObjective(contextualState);
    }

    private boolean stageAsset(final String assetPath, final String fileName) {
        final File destination = new File(getFilesDir(), fileName);
        final File parent = destination.getParentFile();
        if (parent != null && !parent.exists() && !parent.mkdirs()) return false;
        try (InputStream source = getAssets().open(assetPath);
             FileOutputStream output = new FileOutputStream(destination, false)) {
            final byte[] buffer = new byte[64 * 1024];
            int read;
            while ((read = source.read(buffer)) != -1) output.write(buffer, 0, read);
            return true;
        } catch (final Exception ignored) {
            return false;
        }
    }

    private int dp(final int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private static float clamp(final float value, final float min, final float max) {
        return Math.max(min, Math.min(max, value));
    }

    private void enterImmersiveMode() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
                View.SYSTEM_UI_FLAG_FULLSCREEN |
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN |
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    @Override
    protected void onActivityResult(final int requestCode, final int resultCode, final Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if(requestCode==CompatibilityReportDialog.SAVE_REQUEST) {
            if(compatibilityReportDialog!=null)compatibilityReportDialog.finishPicker(resultCode,data);
            return;
        }
        if (requestCode == REQUEST_SAVE_BENCHMARK_SUMMARY) {
            finishBenchmarkSummaryPicker(resultCode, data);
            return;
        }
        if (requestCode == REQUEST_SAVE_PLAYTEST) {
            finishPlaytestPicker(resultCode, data);
            return;
        }
        if (requestCode != REQUEST_SAVE_BENCHMARK || resultCode != RESULT_OK ||
                data == null || data.getData() == null) {
            return;
        }
        try (OutputStream output = getContentResolver().openOutputStream(data.getData(), "wt")) {
            if (output == null) throw new IllegalStateException("Document provider returned no output stream.");
            output.write(latestBenchmarkReport.getBytes(StandardCharsets.UTF_8));
            Toast.makeText(this, R.string.report_saved, Toast.LENGTH_SHORT).show();
        } catch (final Exception error) {
            Log.e(TAG, "Failed to save benchmark report.", error);
            Toast.makeText(this, R.string.report_save_failed, Toast.LENGTH_LONG).show();
        }
    }

    private boolean isBackExitBoundary() {
        return menuVisible && (startupUiVisible || entryMenuEnabled || firstMenu) && (startupUiVisible || !entryMenuSidePage) &&
                !entryPlayRequested && !interfaceVisible && !graphicsVisible && !graphicsSceneRestoring &&
                !playtestReportVisible && !diagnosticsVisible && !rtLabVisible &&
                !benchmarkSummaryVisible && !benchmarkReportVisible && !benchmarkRunning &&
                benchmarkAutomationId == null && !deathOverlayVisible && !endingOverlayVisible;
    }

    private void dismissBackExitConfirmation() {
        final AlertDialog dialog = backExitDialog;
        backExitDialog = null;
        if (dialog != null) dialog.dismiss();
    }

    private void showBackExitConfirmation() {
        if (!isBackExitBoundary() || isFinishing() || isDestroyed()) return;
        if (backExitDialog != null && backExitDialog.isShowing()) return;
        final AlertDialog dialog = new AlertDialog.Builder(this)
                .setTitle("Exit The Horde?")
                .setMessage("Close The Horde and return to Android?")
                .setNegativeButton("Stay", null)
                .setPositiveButton(R.string.quit, null)
                .create();
        backExitDialog = dialog;
        dialog.setOnDismissListener(ignored -> {
            if (backExitDialog == dialog) backExitDialog = null;
        });
        dialog.setCanceledOnTouchOutside(true);
        dialog.show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(view -> {
            // A delayed tap cannot exit after navigation, lifecycle cancellation or a newer dialog.
            final boolean current = backExitDialog == dialog && dialog.isShowing() && isBackExitBoundary() &&
                    !isFinishing() && !isDestroyed();
            dialog.dismiss();
            if (current) finishAndRemoveTask();
        });
        installControllerDialog(dialog);
        final Button stay = dialog.getButton(AlertDialog.BUTTON_NEGATIVE);
        stay.setFocusableInTouchMode(true);
        stay.requestFocus();
    }

    @Override
    public void onBackPressed() {
        if (environmentSurveyMode) { finishEnvironmentSurvey(3); return; }
        if(openingBenchmarkRecoveryRejected){finish();return;}
        if(startupUiVisible) {
            if(backExitDialog!=null && backExitDialog.isShowing())dismissBackExitConfirmation();
            else showBackExitConfirmation();
            return;
        }
        if(openingBenchmarkPending()) {
            cancelOpeningBenchmarkRequest(); showOpeningBenchmarkProgress(); return;
        }
        if(benchmarkReportVisible && entryMenuEnabled && !benchmarkSummaryVisible) {
            playSound("ui_back",.18f); showMainMenu(false); return;
        }
        if(campaignConfirmation!=null && campaignConfirmation.isShowing()) {
            dismissCampaignConfirmation(); return;
        }
        if(campaignMenuVisible) { backFromCampaignMenu(); return; }
        if(lookoutObjectiveVisible) {
            cancelLookoutObjective();return;
        }
        if (backExitDialog != null && backExitDialog.isShowing()) {
            backExitDialog.cancel();
            return;
        }
        if (benchmarkSummaryVisible) {
            showBenchmarkReport(true);
            return;
        }
        if (playtestReportVisible) {
            requestClosePlaytestReport();
            return;
        }
        if (graphicsVisible) {
            if (graphicsPreviewWanted) returnFromGraphicsPreview();
            else requestGraphicsRevert(true);
            return;
        }
        if (interfaceVisible) { showSettings(); return; }
        if (EntryMenuState.shouldCancelPendingPlayOnBack(entryMenuEnabled, entryPlayRequested)) {
            playSound("ui_back", 0.18f);
            cancelPendingEntryPlay();
            return;
        }
        if (rtLabVisible) {
            closeRtLab();
            return;
        }
        if (diagnosticsVisible) {
            diagnosticsVisible = false;
            diagnosticsPanel.setVisibility(View.GONE);
            showMainMenu(false);
            return;
        }
        if (entryMenuEnabled && menuVisible && entryMenuSidePage) {
            playSound("ui_back", 0.18f);
            showMainMenu(false);
            return;
        }
        if (entryMenuEnabled && menuVisible) {
            // The Entry front page owns Back until native reports current Showcase
            // presentation; staying in the confirmation never hides or unpauses it.
            playSound("ui_back", 0.18f);
            showBackExitConfirmation();
            return;
        }
        if (deathOverlayVisible) {
            return;
        }
        if (endingOverlayVisible) {
            continueAfterEnding();
            return;
        }

        if (benchmarkAutomationId != null && !benchmarkAutomationFinishing) {
            finishBenchmarkAutomation(3);
            return;
        }
        if (benchmarkRunning) {
            ProbeBridge.cancelBenchmark();
            benchmarkRunning = false;
            playSound("ui_back", 0.18f);
            showMainMenu(false);
        } else if (benchmarkReportVisible) {
            playSound("ui_back", 0.18f);
            showMainMenu(false);
        } else if (!menuVisible) {
            playSound("menu_toggle", 0.20f);
            showMainMenu(false);
        } else {
            if (firstMenu) {
                showBackExitConfirmation();
            } else {
                playSound("ui_back", 0.18f);
                hideMenu();
            }
        }
    }

    private void relayoutMenuForViewport() {
        if(menuScrim==null)return;
        int left=dp(16),right=dp(16),top=dp(16),bottom=dp(16);
        WindowInsets insets=menuScrim.getRootWindowInsets();
        if(insets!=null) {
            left+=insets.getStableInsetLeft();right+=insets.getStableInsetRight();
            top+=insets.getStableInsetTop();bottom+=insets.getStableInsetBottom();
            if(Build.VERSION.SDK_INT>=28 && insets.getDisplayCutout()!=null) {
                left=Math.max(left,insets.getDisplayCutout().getSafeInsetLeft()+dp(16));
                right=Math.max(right,insets.getDisplayCutout().getSafeInsetRight()+dp(16));
                top=Math.max(top,insets.getDisplayCutout().getSafeInsetTop()+dp(16));
                bottom=Math.max(bottom,insets.getDisplayCutout().getSafeInsetBottom()+dp(16));
            }
        }
        int width=menuScrim.getWidth()>0?menuScrim.getWidth():getResources().getDisplayMetrics().widthPixels;
        int height=menuScrim.getHeight()>0?menuScrim.getHeight():getResources().getDisplayMetrics().heightPixels;
        for(int i=0;i<menuScrim.getChildCount();i++) {
            View child=menuScrim.getChildAt(i);
            if(!(child instanceof ScrollView))continue;
            FrameLayout.LayoutParams p=(FrameLayout.LayoutParams)child.getLayoutParams();
            final boolean side=entryMenuEnabled && entryMenuSidePage;
            int available=Math.max(dp(48),width-left-right);
            p.width=side?Math.min(dp(400),Math.min(available,(int)(width*(height>=width?.90f:.42f)))):Math.min(dp(520),available);
            p.height=side?FrameLayout.LayoutParams.WRAP_CONTENT:FrameLayout.LayoutParams.MATCH_PARENT;
            p.gravity=side?(height>=width?Gravity.BOTTOM|Gravity.START:Gravity.CENTER_VERTICAL|Gravity.START):Gravity.CENTER_HORIZONTAL;
            p.setMargins(left,top,right,bottom);child.setLayoutParams(p);
        }
        if(controllerMode)ControllerNavigation.ensureFocus(controllerUiRoot());
    }

    private static boolean viewportConfigurationChanged(Configuration previous, Configuration current) {
        return previous == null || previous.orientation != current.orientation ||
                previous.screenWidthDp != current.screenWidthDp || previous.screenHeightDp != current.screenHeightDp;
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        if (environmentSurveyMode) { finishEnvironmentSurvey(3); return; }
        final Configuration previous = lastAppliedConfiguration;
        final boolean viewportChanged = viewportConfigurationChanged(previous, newConfig);
        lastAppliedConfiguration = new Configuration(newConfig);
        Log.i("HordeControllerConfig", "handled keyboard=" + newConfig.keyboard + " keyboardHidden=" +
                newConfig.keyboardHidden + " navigation=" + newConfig.navigation + " viewportChanged=" +
                viewportChanged + " previousViewport=" + (previous == null ? "none" :
                previous.orientation + "/" + previous.screenWidthDp + "x" + previous.screenHeightDp) +
                " newViewport=" + newConfig.orientation + "/" + newConfig.screenWidthDp + "x" + newConfig.screenHeightDp +
                " smallestWidth=" + newConfig.smallestScreenWidthDp + " screenLayout=" + newConfig.screenLayout +
                " surfaceGeneration=" + surfaceRequestGeneration + " resumed=" + resumed);
        // Controller attach/detach can change keyboard/navigation configuration without
        // changing the viewport. Neutralize held axes while keeping the live RT surface,
        // menu focus, and any acknowledged graphics trial intact.
        clearTouchState();
        if (!viewportChanged) return;
        if(openingBenchmarkPending() && openingBenchmarkProvisional)cancelOpeningBenchmarkRequest();
        applyInterfacePresentation();
        if (menuScrim == null) return;
        if (configurationLayoutListener != null) {
            menuScrim.removeOnLayoutChangeListener(configurationLayoutListener);
            configurationLayoutListener = null;
        }
        final int oldWidth = menuScrim.getWidth();
        final int oldHeight = menuScrim.getHeight();
        configurationLayoutListener = (view, left, top, right, bottom, oldLeft, oldTop, oldRight, oldBottom) -> {
            if (right - left == oldWidth && bottom - top == oldHeight) return;
            view.removeOnLayoutChangeListener(configurationLayoutListener);
            configurationLayoutListener = null;
            view.post(() -> {
                if (isFinishing()) return;
                applyInterfacePresentation();
                relayoutMenuForViewport();
                if (graphicsVisible) {
                    // Builders read only UI state; trial/ACK/timer state remains in the activity.
                    showGraphicsPage();
                } else if (entryMenuEnabled && !entryMenuSidePage && menuVisible &&
                        !diagnosticsVisible && !deathOverlayVisible && !endingOverlayVisible &&
                        !benchmarkRunning && !benchmarkReportVisible && !benchmarkSummaryVisible &&
                        !playtestReportVisible && !rtLabVisible && !developerOverlayVisible &&
                        !debugCaptureUiSuppressed &&
                        (playtestDecisionDialog == null || !playtestDecisionDialog.isShowing())) {
                    // showEntryMenu(false) rebuilds the front composition without clearing the
                    // native Play request or its serial. Side pages retain their own scroll state.
                    showEntryMenu(false);
                }
            });
        };
        menuScrim.addOnLayoutChangeListener(configurationLayoutListener);
        menuScrim.requestLayout();
    }
    @Override
    protected void onResume() {
        super.onResume();
        if (benchmarkSummarySendControls != null) benchmarkSummarySendControls.resume();
        if (compatibilityReportDialog != null) compatibilityReportDialog.resumeSubmission();
        if (environmentSurveyMode) {
            resumed = true;
            enterImmersiveMode();
            startEnvironmentSurveySurface();
            return;
        }
        logSurfaceLifecycle("resume");
        if (musicPlayback != null) musicPlayback.setSuspended(true); // Wait for a ready new surface.
        resumed = true;
        if(openingBenchmarkRecoveryRejected){showOpeningBenchmarkRecoveryBlocked();return;}
        if(startupUiVisible)showStartupLoading();
        if(openingBenchmarkRecovered)cancelOpeningBenchmarkRequest(); // Before resume/start can advance a frame.
        if(campaignMenuVisible || campaignRequest!=0 || confirmedRetryPending) {
            handler.removeCallbacks(refreshCampaignMenu);
            handler.post(refreshCampaignMenu);
        }
        handler.removeCallbacks(menuAmbienceFrame);
        handler.post(menuAmbienceFrame);
        controllerInput.suspend(SystemClock.uptimeMillis());
        requestControllerFrame();
        enterImmersiveMode();
        final boolean hadSurfaceGeneration = surfaceRequestGeneration != 0;
        resumeSurfaceForLifecycle();
        startSurfaceIfReady();
        if (hadSurfaceGeneration && surfaceRequestGeneration != 0) {
            setGameplayPaused(menuVisible || diagnosticsVisible || openingBenchmarkCancelRequested);
            if (entryMenuEnabled) publishEntryMenuState();
        }
        if(openingBenchmarkPending()) {
            showOpeningBenchmarkProgress();
            handler.removeCallbacks(refreshOpeningBenchmark); handler.post(refreshOpeningBenchmark);
        }
        if (rtLabVisible) handler.post(refreshRtLabTelemetry);
        graphicsPollTime = SystemClock.elapsedRealtime();
        if (graphicsRecovering) handler.post(refreshGraphics);
        scheduleStartupUpdateCheck();
        if (pendingUpdateDecision != null) {
            final String decision = pendingUpdateDecision;
            final boolean manualRequest = pendingUpdateManualRequest;
            pendingUpdateDecision = null;
            handler.post(() -> presentUpdateDecision(decision, manualRequest));
        }
    }

    private void enableLivePlaytestLink(Intent intent) {
        if (BuildConfig.DEBUG && livePlaytestLink == null && surfaceView != null &&
                getPackageName().endsWith(".bellwether.playtest") && intent.getBooleanExtra("horde.playtest.link", false))
            livePlaytestLink = new LivePlaytestLink(surfaceView);
    }

    @Override
    protected void onNewIntent(final Intent intent) {
        super.onNewIntent(intent);
        if(openingBenchmarkRecoveryRejected)return;
        if (environmentSurveyMode || EnvironmentSurveyRequest.isSurvey(intent)) {
            Log.w("HordeEnvironmentSurvey", "Survey intents require a fresh Activity; no live reconfiguration");
            return;
        }
        if(openingBenchmarkPending()) {
            cancelOpeningBenchmarkRequest();
            Log.w(TAG,"New automation intent rejected while the opening benchmark owner is returning.");
            return;
        }
        setIntent(intent);
        enableLivePlaytestLink(intent);
        if (consumeBenchmarkAutomationIntent(intent, false)) {
            clearVerticalProofFeedbackSelection();
        } else {
            consumeDebugAutomationIntent(intent);
        }
        if (entryMenuEnabled && (debugAutomationAutostart || debugCaptureUiSuppressed ||
                pendingDebugCheckpoint >= 0 || pendingDebugCapture || pendingDebugReplay ||
                benchmarkAutomationId != null || debugRtLabAccess)) {
            entryMenuEnabled = false;
            entryPlayRequested = false;
            handler.removeCallbacks(refreshEntryMenu);
            try { ProbeBridge.setEntryMenu(false, false, isReducedMotionEnabled(), false,
                    surfaceRequestGeneration); }
            catch (RuntimeException | LinkageError ignored) { /* The automation path still owns its native request. */ }
        }
        if (debugRtLabAccess && menuVisible && !deathOverlayVisible && !endingOverlayVisible) {
            showMainMenu(false);
        }
    }

    @Override
    protected void onPause() {
        dismissCombatTeachingCard();
        if (benchmarkSummarySendControls != null) benchmarkSummarySendControls.interrupt();
        if (compatibilityReportDialog != null) compatibilityReportDialog.interruptSubmission();
        if (environmentSurveyMode) {
            resumed = false;
            finishEnvironmentSurvey(3);
            super.onPause();
            return;
        }
        hideKitCompassHud();
        if(openingBenchmarkRecoveryRejected){resumed=false;super.onPause();return;}
        cancelOpeningBenchmarkRequest();
        handler.removeCallbacks(refreshOpeningBenchmark);
        if(lookoutObjectiveVisible)showMainMenu(false);
        if (pendingDebugMotionGraphics != null) {
            pendingDebugMotion = pendingDebugMotionId = null;
            pendingDebugMotionGraphics = null;
            debugAutomationAutostart = false;
            Log.w(TAG, "Pending performance motion cancelled by pause before arming.");
        }
        stopChapterAmbience();
        stopKitAnkleFoley();
        campaignAcknowledgedToken=campaignAcknowledgedGeneration=0;
        campaignRebaseAttemptToken=campaignRebaseAttemptGeneration=campaignRebaseAttemptRevision=0;
        dismissCampaignConfirmation();
        if(campaignRequest!=0 || confirmedRetryPending || (campaignState!=null && campaignState.pending())) {
            long cancellation=0;
            try { cancellation=ProbeBridge.requestCampaign(CampaignMenuState.CANCEL,0,0,surfaceRequestGeneration); }
            catch(RuntimeException | LinkageError ignored) { /* Native lifecycle also revokes stale work. */ }
            campaignRequest=0;
            if(campaignFromDeath && !campaignDeathLoadCommitted) {
                campaignReturnToDeathWhenSettled=true;
                if(cancellation>0) { campaignRequest=cancellation; campaignAction=CampaignMenuState.CANCEL; }
            }
            campaignLocalMessage="Interrupted. Check your saves before trying again.";
        }
        handler.removeCallbacks(refreshCampaignMenu);
        dismissBackExitConfirmation();
        pauseChapterVoice(true);
        cancelCombatTeachingPromptPoll();
        clearCombatTeachingPrompt();
        clearRunIntent();
        clearTouchState();
        handler.removeCallbacks(refreshEntryMenu);
        if (entryMenuEnabled) {
            entryPlayRequested = false;
            entryMenuFailed = false;
            if (surfaceRequestGeneration > 0) {
                try { ProbeBridge.setEntryMenu(true, entryMenuSidePage, isReducedMotionEnabled(), false,
                        surfaceRequestGeneration); }
                catch (RuntimeException | LinkageError ignored) { /* Lifecycle cleanup is best effort. */ }
            }
        }
        cancelGraphicsSave();
        graphicsPreviewImageOnly = false;
        dismissGraphicsPreviewDetails();
        if (keeperRevealTitle != null) keeperRevealTitle.setVisibility(View.GONE);
        if (graphicsVisible) {
            graphicsPreviewWanted = false;
            graphicsSceneRestoring = false;
            ProbeBridge.setGraphicsPreview(false, true, false, 0, false, 0);
            graphicsRequestSerial = setNativeGraphics(graphicsConfirmed); // New surface starts from confirmed settings.
            graphicsRecovering = GraphicsPreferences.hasPending(preferences);
            graphicsVisible = false;
            handler.removeCallbacks(refreshGraphics);
            showSettings();
        }
        resumed = false;
        handler.removeCallbacks(menuAmbienceFrame);
        stopMenuAmbience();
        handler.removeCallbacks(controllerFrame); controllerFrameScheduled = false;
        reconcilePlaytestReportForPause(); // A document-picker pause leaves local export untouched.
        if (musicPlayback != null) musicPlayback.setSuspended(true);
        if (benchmarkAutomationId != null && !benchmarkAutomationFinishing) {
            finishBenchmarkAutomation(3);
        }
        handler.removeCallbacks(runStartupUpdateCheck);
        startupUpdateCheckScheduled = false;
        handler.removeCallbacks(refreshRtLabTelemetry);
        stopChapterAmbience();
        ++delayedGameplayFeedbackGeneration;
        stopPrivateLichRevivalAudio();
        suspendAndResetWaterfall();
        if (vibrator != null) vibrator.cancel();
        if (!campaignFromDeath && (deathOverlayVisible || retryPending || endingOverlayVisible)) {
            retryPending = false;
            deathOverlayVisible = false;
            endingOverlayVisible = false;
            endingOverlayDismissed = false;
            lastPlayerLifePhase = PLAYER_ALIVE;
            updateVitalityHud(3, 3);
            showMainMenu(false);
        }
        if (benchmarkRunning && !openingBenchmarkPending()) {
            ProbeBridge.cancelBenchmark();
            benchmarkRunning = false;
            showMainMenu(false);
        }
        setGameplayPaused(true);
        logSurfaceLifecycle("pause");
        // A controller/system overlay can pause us briefly while the surface is
        // valid. Native owner work stops now; onStop or destruction retires it.
        suspendSurfaceForLifecycle();
        super.onPause();
    }

    @Override
    protected void onStop() {
        if (environmentSurveyMode) {
            stopEnvironmentSurveySurface();
            if (shouldForceIdlePipelineTrim()) signalTerminalIdlePipelineTrim();
            super.onStop(); return;
        }
        if(openingBenchmarkRecoveryRejected){super.onStop();return;}
        logSurfaceLifecycle("stop");
        stopSurface();
        super.onStop();
    }

    @Override
    public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        // UI_HIDDEN is a routine Home transition, not a memory pressure signal.
        if ((level >= TRIM_MEMORY_RUNNING_LOW && level < TRIM_MEMORY_UI_HIDDEN) ||
                level >= TRIM_MEMORY_BACKGROUND) {
            trimIdlePipelinesForMemoryPressure();
        }
    }

    @Override
    public void onLowMemory() {
        super.onLowMemory();
        trimIdlePipelinesForMemoryPressure();
    }

    @Override
    protected void onSaveInstanceState(Bundle state) {
        if (environmentSurveyMode) { super.onSaveInstanceState(state); return; }
        retainOpeningBenchmarkClient();
        if(openingBenchmarkRecoveryClient!=null)openingBenchmarkRecoveryClient.save(state);
        super.onSaveInstanceState(state);
    }

    @Override
    protected void onDestroy() {
        if (livePlaytestLink != null) livePlaytestLink.close();
        if(compatibilityReportDialog!=null)compatibilityReportDialog.close();
        if (environmentSurveyMode) {
            finishEnvironmentSurvey(3);
            stopEnvironmentSurveySurface();
            if (shouldForceIdlePipelineTrim()) signalTerminalIdlePipelineTrim();
            reportExecutor.shutdownNow();
            updateExecutor.shutdownNow();
            super.onDestroy();
            return;
        }
        if(campaignEndFailureDialog!=null)campaignEndFailureDialog.dismiss();
        retainOpeningBenchmarkClient(); // Includes finish/swipe paths with no Bundle callback.
        if(openingBenchmarkRecoveryRejected) {
            if (shouldForceIdlePipelineTrim()) signalTerminalIdlePipelineTrim();
            handler.removeCallbacksAndMessages(null);
            if(inputManager!=null)inputManager.unregisterInputDeviceListener(controllerDevices);
            if(debugRetryReceiver!=null)unregisterReceiver(debugRetryReceiver);
            reportExecutor.shutdownNow();updateExecutor.shutdownNow();
            if(musicPlayback!=null){musicPlayback.close();musicPlayback=null;}
            if(soundPool!=null)soundPool.release();
            super.onDestroy();return;
        }
        cancelOpeningBenchmarkRequest();
        invalidateLookoutObjective();
        campaignDestroyed=true;
        dismissCampaignConfirmation();
        dismissBackExitConfirmation();
        logSurfaceLifecycle("destroy");
        handler.removeCallbacks(controllerFrame);
        if (inputManager != null) inputManager.unregisterInputDeviceListener(controllerDevices);
        controllerDialog = null; controllerDialogs.clear(); controllerFocusedDialogs.clear();
        closeBenchmarkSummaryReview();
        dismissGraphicsPreviewDetails();
        invalidateRemotePlaytest(true);
        if (playtestExport != null) playtestExport.cancel();
        playtestReportVisible = false;
        reportExecutor.shutdownNow();
        if (musicPlayback != null) { musicPlayback.close(); musicPlayback = null; }
        handler.removeCallbacksAndMessages(null);
        updateExecutor.shutdownNow();
        if (vibrator != null) vibrator.cancel();
        if (debugRetryReceiver != null) {
            unregisterReceiver(debugRetryReceiver);
            debugRetryReceiver = null;
        }
        stopSurface();
        if (menuAmbience != null) { menuAmbience.close(); menuAmbience = null; }
        if (soundPool != null) soundPool.release();
        chapterVoiceStream = 0;
        if (waterfallPlayback != null) { waterfallPlayback.close(); waterfallPlayback = null; }
        super.onDestroy();
    }
}
