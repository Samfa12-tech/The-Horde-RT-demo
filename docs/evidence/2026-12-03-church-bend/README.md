# Bellwether church bend on Windows

These native Debug captures show two fixed standing views with the admitted Record Keeper, the held lantern, and production daylight and fire lighting. Both pairs matched camera position, ground support, view angles, fire emitters, shadow settings, and RT shader hashes. All four 960 × 540 frames completed Vulkan ray tracing and presented on the RTX 5050 Laptop GPU with driver 621.47.

- **Below the writing ledge.** The original retaining face fills the foreground, with the keeper and lamp above at right. The candidate post and rail silhouette mark the western way around. The top of the sign is clipped in this uphill view. [Before and after](lower-before-after.jpg)
- **West flank toward the turn.** The original path runs into the church’s shadow. The candidate rail makes the outer edge visible against the daylight, and the raised bell marker is fully in view beside the turn. [Before and after](trail-before-after.jpg)

The development checkpoints imported the two poses and verified standing support and capsule clearance. The ordinary Windows Release playtest loaded a copied register save, walked from the hearth to the shrine-side path, and returned around the new rail. The player backed up once to regain the middle of the path, then turned at the bell and showed the register to the keeper. The autosave recorded his reading and the normal reward prompt appeared. The operator knew the route and used the marker position for alignment. [Ordinary player views](ordinary-church-return.jpg) · [Walk and package identities](playtest.json)

A second Release walk reproduced the earlier mistake below the writing ledge. The player backed away into the lower meadow, followed the rail to its open north end, and walked along the inside to the keeper. The register prompt and handoff worked in the same session after one initial load. [Lower approach recovery](low-return.json)

The town loader checks the compiled collision triangle count. Each executable was linked against the corresponding town’s generated count. The receipt records both executable and town hashes, camera coordinates, and the presented RT frames. [Capture receipt](capture-receipt.json)

The new rail and sign add 660 triangles to the town, sharing the existing eight render primitives and seven materials. The combined village and forest fixture fits 146,621 solid contact triangles in a capacity of 147,805, leaving 968 after reserving 216 for the refill basins. The old resource test overcounted bark triangles on the current middle-distance pine and alder meshes. Its expectation now follows the authored roster. [Blender source and authoring receipt](../../../assets/models/world/source/bellwether-village-life-v1/authoring-receipt.json)
