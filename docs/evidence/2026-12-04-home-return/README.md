# Bellwether Android Home return

On the S26 Ultra control, the first RT frame after a 3.309-second Home interruption took 1.698 seconds. After 30.368 seconds at Home it took 18.598 seconds, including 17.393 seconds compiling two pipelines. The private game process survived both interruptions. The driver returned a 32-byte cache header after expiration. [Measured control, device, settings and copied slot](../2026-12-02-bellwether-acceptance/android-home.json)

## Private candidate

| Artifact | Identifier |
| --- | --- |
| Source embedded in the ARM64 library | `dbdfafafe55e2c061cc1f1e0d54e01f65c7deb9b` |
| APK SHA-256 | `d6b4ac5e4bba83c1cf7eb65f6309ba71db4cdbb69be9a5917f85bdb4f2db727c` |
| Prior APK for the paired test | `906c1ca6f302d6ba9f4c63a23a8b9ecfd9d881aebaff66f41dfde1333f0a8b53` |
| Package | `com.samfa12.hordelanternrt.debug.bellwether.playtest`, 1.8.0-debug, ARM64, Shipping/Mobile shaders |

All 297 packaged asset files match the prior APK byte for byte. The package passed signature v2 and 16 KiB alignment checks. Android lint completed and 90 JVM tests passed across the surface, campaign menu, benchmark lifecycle and teaching UI suites. The native surface mailbox test passed, including trim before and after retirement, a parked owner's wakeup, and admission of a replacement generation.

On Home, the game releases the old scene and surface after the GPU is idle. A regular return can reuse the device and compiled pipelines for up to 90 seconds if Android reports healthy memory on a device outside the low-RAM class. An unavailable or low-memory reading keeps the 15-second window. A memory trim or explicit finish can release the cached device sooner. A trim that races with surface replacement leaves active rendering alone. These callbacks signal the existing native owner thread. [Android memory callbacks](https://developer.android.com/reference/android/content/ComponentCallbacks2)

## Next handset check

Use the same isolated copy of the earned hearth slot, graphics settings and hidden diagnostics overlay on both APKs. Compare cold launch, a short Home return and a 30-second return. During the 30-second interval, sample process PSS and RSS at 5, 20 and 28 seconds. Record the retained pipeline count, release reason, time to first RT frame, first accepted Pause tap and save hash. An additional candidate return after expiry or an Android memory trim checks the cold recovery path. Leave the known-good pair available until the comparison is finished.

The S26 was disconnected when this package was built. Background memory cost, phone input and player-visible return time are pending.
