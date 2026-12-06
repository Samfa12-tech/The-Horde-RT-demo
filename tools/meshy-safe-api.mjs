#!/usr/bin/env node

import { createHash } from "node:crypto";
import { readFile, writeFile } from "node:fs/promises";
import { basename, resolve } from "node:path";

const baseUrl = "https://api.meshy.ai";
const apiKey = process.env.MESHY_API_KEY;
if (!apiKey) throw new Error("MESHY_API_KEY is not available in the environment.");

const [operation, ...args] = process.argv.slice(2);
const headers = { Authorization: `Bearer ${apiKey}` };

async function request(path, options = {}) {
  // No retry or fallback: an ambiguous POST may already have charged credits.
  let response;
  try {
    response = await fetch(`${baseUrl}${path}`, {
      ...options,
      redirect: "error",
      headers: { ...headers, ...(options.headers ?? {}) },
    });
  } catch {
    throw new Error("Meshy request failed before a response; check task history before retrying.");
  }
  if (!response.ok) {
    throw new Error(`Meshy request failed with HTTP ${response.status}.`);
  }
  return response;
}

async function readPayload(requestPath) {
  const raw = await readFile(resolve(requestPath), "utf8");
  let payload;
  try { payload = JSON.parse(raw); } catch {
    throw new Error("Meshy request file is not valid JSON.");
  }
  if (!payload || typeof payload !== "object" || Array.isArray(payload)) {
    throw new Error("Meshy request must be a JSON object.");
  }
  return payload;
}

async function responseJson(response) {
  try { return await response.json(); } catch {
    throw new Error("Meshy returned invalid JSON; check task history before retrying a create.");
  }
}

async function submitTask(endpoint, payload) {
  const response = await request(`/openapi/v2/${endpoint}`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });
  const task = await responseJson(response);
  // Text-to-3D temporarily also returns result; all v2 creates return id.
  if (typeof task?.id !== "string" || !task.id.trim()) {
    throw new Error("Meshy task creation returned no task id; check task history before retrying.");
  }
  console.log(JSON.stringify({ taskId: task.id }));
}

async function readTask(taskId, expectedType) {
  if (!taskId || taskId === "." || taskId === "..") throw new Error("Invalid Meshy task id.");
  const task = await responseJson(await request(`/openapi/v2/tasks/${encodeURIComponent(taskId)}`));
  if (!task || task.id !== taskId || typeof task.status !== "string" ||
      (expectedType && task.type !== expectedType)) {
    throw new Error("Meshy returned an unexpected task.");
  }
  return task;
}

async function createTask(requestPath) {
  const payload = await readPayload(requestPath);
  // Never combine preview and refine automatically: preserve the approval boundary.
  if (Object.hasOwn(payload, "mode") || Object.hasOwn(payload, "preview_task_id")) {
    throw new Error("Legacy Text-to-3D mode is retired. Use should_texture:false for mesh approval, then create-retexture with the approved task id, or explicitly approve a one-call payload.");
  }
  if (Object.hasOwn(payload, "ultra_mode") || ["meshy-7", "meshy-7-ultra", "lowpoly"].includes(payload.ai_model)) {
    throw new Error("Migrate the legacy geometry model/settings explicitly before creating a task.");
  }
  if (payload.should_texture !== false && !payload.texture_model) {
    throw new Error("A textured Text-to-3D request requires an explicit texture_model.");
  }
  if (payload.texture_prompt && payload.texture_image_url) {
    throw new Error("Choose texture_prompt or texture_image_url, not both.");
  }
  if (payload.count !== undefined && payload.count !== 1) {
    throw new Error("Only one Meshy task per create is supported.");
  }
  await submitTask("text-to-3d", payload);
}

// Explicit new commands for split workflows; never chain chargeable tasks implicitly.
async function createFollowup(endpoint, requestPath) {
  const payload = await readPayload(requestPath);
  if (endpoint === "retexture" && !payload.texture_model) {
    throw new Error("Retexture requires an explicit texture_model.");
  }
  await submitTask(endpoint, payload);
}

function validateGlb(bytes) {
  if (bytes.length < 20 || bytes.toString("ascii", 0, 4) !== "glTF" ||
      bytes.readUInt32LE(4) !== 2 || bytes.readUInt32LE(8) !== bytes.length) {
    throw new Error("Invalid GLB header or length.");
  }
  let offset = 12;
  let first = true;
  while (offset < bytes.length) {
    if (offset + 8 > bytes.length) throw new Error("Truncated GLB chunk header.");
    const length = bytes.readUInt32LE(offset);
    const type = bytes.readUInt32LE(offset + 4);
    offset += 8;
    if (length % 4 !== 0 || offset + length > bytes.length) throw new Error("Invalid GLB chunk length.");
    if (first) {
      if (type !== 0x4e4f534a) throw new Error("Missing GLB JSON chunk.");
      let gltf;
      try { gltf = JSON.parse(bytes.toString("utf8", offset, offset + length)); } catch {
        throw new Error("Invalid GLB JSON chunk.");
      }
      if (gltf?.asset?.version !== "2.0") throw new Error("Invalid glTF asset version.");
      first = false;
    }
    offset += length;
  }
}

function hasUrl(value) {
  return typeof value === "string" && value.trim().length > 0;
}

async function downloadGlb(modelUrl) {
  let url;
  try { url = new URL(modelUrl); } catch { throw new Error("Invalid Meshy GLB URL."); }
  if (url.protocol !== "https:" || url.username || url.password) {
    throw new Error("Meshy GLB URL must use HTTPS without credentials.");
  }
  let response;
  try {
    // Asset URLs are signed. Never forward the API Authorization header or log URLs.
    response = await fetch(modelUrl, { redirect: "error" });
  } catch { throw new Error("Meshy GLB download failed."); }
  if (!response.ok) throw new Error(`Meshy GLB download failed with HTTP ${response.status}.`);
  let bytes;
  try { bytes = Buffer.from(await response.arrayBuffer()); } catch { throw new Error("Meshy GLB download could not be read."); }
  validateGlb(bytes);
  return bytes;
}

async function status(taskId) {
  const result = await readTask(taskId);
  console.log(JSON.stringify({
    id: result.id,
    type: result.type,
    status: result.status,
    progress: result.progress,
    createdAt: result.created_at,
    startedAt: result.started_at,
    finishedAt: result.finished_at,
    consumedCredits: result.consumed_credits,
    errorCode: result.task_error?.code ?? null,
  }));
}

async function taskMetadata(taskId) {
  const result = await readTask(taskId);
  console.log(JSON.stringify({
    id: result.id,
    type: result.type,
    status: result.status,
    prompt: result.input?.prompt,
    negativePrompt: result.input?.negative_prompt,
    artStyle: result.input?.art_style,
    aiModel: result.input?.ai_model,
    topology: result.input?.topology,
    targetPolycount: result.input?.target_polycount,
    shouldRemesh: result.input?.should_remesh,
    symmetryMode: result.input?.symmetry_mode,
    moderation: result.input?.moderation,
    texturePrompt: result.input?.texture_prompt,
    enablePbr: result.input?.enable_pbr,
    textureImageResolution: result.input?.texture_image_resolution ?? result.input?.texture_resolution,
    createdAt: result.created_at,
    consumedCredits: result.consumed_credits,
  }));
}

async function download(taskId, outputPath) {
  const result = await readTask(taskId);
  if (result.status !== "SUCCEEDED" || !hasUrl(result.output?.model_urls?.glb)) {
    throw new Error("Meshy task is not a successful GLB result.");
  }
  const bytes = await downloadGlb(result.output?.model_urls.glb);
  const resolved = resolve(outputPath);
  await writeFile(resolved, bytes);
  console.log(JSON.stringify({
    taskId,
    file: basename(resolved),
    bytes: bytes.length,
    sha256: createHash("sha256").update(bytes).digest("hex"),
  }));
}

async function createRemesh(requestPath) {
  const payload = await readPayload(requestPath);
  const removed = ["resize_height", "resize_longest_side", "origin_at", "auto_size", "convert_format_only", "alpha_thumbnail"];
  if (removed.some(key => Object.hasOwn(payload, key))) {
    throw new Error("Legacy remesh options require explicit migration. Approve resize/convert separately; do not silently discard sizing or start extra paid tasks.");
  }
  // Preserve the existing GLB download contract without changing explicit formats.
  if (payload.target_formats === undefined) payload.target_formats = ["glb"];
  await submitTask("remesh", payload);
}

async function remeshStatus(taskId) {
  const result = await readTask(taskId, "remesh");
  console.log(JSON.stringify({
    id: result.id,
    type: result.type,
    status: result.status,
    progress: result.progress,
    createdAt: result.created_at,
    startedAt: result.started_at,
    finishedAt: result.finished_at,
    consumedCredits: result.consumed_credits,
    hasGlb: hasUrl(result.output?.model_urls?.glb),
    errorCode: result.task_error?.code ?? null,
  }));
}

async function remeshMetadata(taskId) {
  const result = await readTask(taskId, "remesh");
  console.log(JSON.stringify({
    id: result.id,
    type: result.type,
    status: result.status,
    targetPolycount: result.input?.target_polycount,
    topology: result.input?.topology,
    resizeHeight: result.input?.resize_height,
    originAt: result.input?.origin_at,
    createdAt: result.created_at,
    consumedCredits: result.consumed_credits,
  }));
}

async function downloadRemesh(taskId, outputPath) {
  const result = await readTask(taskId, "remesh");
  if (result.status !== "SUCCEEDED" || !hasUrl(result.output?.model_urls?.glb)) {
    throw new Error("Meshy remesh task is not a successful GLB result.");
  }
  const bytes = await downloadGlb(result.output?.model_urls.glb);
  const resolved = resolve(outputPath);
  await writeFile(resolved, bytes);
  console.log(JSON.stringify({
    taskId,
    file: basename(resolved),
    bytes: bytes.length,
    sha256: createHash("sha256").update(bytes).digest("hex"),
  }));
}

async function createRig(modelPath, heightMeters) {
  const height = Number(heightMeters);
  if (!heightMeters.trim() || !Number.isFinite(height) || height < 0) {
    throw new Error("Rig height must be a finite non-negative number of metres.");
  }
  const bytes = await readFile(resolve(modelPath));
  validateGlb(bytes);
  if (bytes.length > 100_000_000) throw new Error("Rig GLB exceeds the 100 MB data URI limit.");
  await submitTask("rigging", {
    model_url: `data:model/gltf-binary;base64,${bytes.toString("base64")}`,
    height_meters: height,
    // v2 defaults to Mixamo; keep the legacy Meshy bone names.
    skeleton_template: "meshyrig",
    include_fingers: false,
  });
}

async function rigStatus(taskId) {
  const result = await readTask(taskId, "rig");
  console.log(JSON.stringify({
    id: result.id,
    status: result.status,
    progress: result.progress,
    createdAt: result.created_at,
    startedAt: result.started_at,
    finishedAt: result.finished_at,
    consumedCredits: result.consumed_credits,
    hasRiggedGlb: hasUrl(result.output?.rigged_character_glb_url),
    hasWalkingGlb: hasUrl(result.output?.basic_animations?.walking_glb_url),
    hasRunningGlb: hasUrl(result.output?.basic_animations?.running_glb_url),
    errorCode: result.task_error?.code ?? null,
  }));
}

async function downloadRig(taskId, variant, outputPath) {
  const result = await readTask(taskId, "rig");
  const modelUrl = variant === "rigged" ? result.output?.rigged_character_glb_url :
    variant === "walking" ? result.output?.basic_animations?.walking_glb_url : null;
  if (result.status !== "SUCCEEDED" || !hasUrl(modelUrl)) {
    throw new Error("Meshy rig task is not a successful requested GLB result.");
  }
  const bytes = await downloadGlb(modelUrl);
  const resolved = resolve(outputPath);
  await writeFile(resolved, bytes);
  console.log(JSON.stringify({
    taskId,
    variant,
    file: basename(resolved),
    bytes: bytes.length,
    sha256: createHash("sha256").update(bytes).digest("hex"),
  }));
}

switch (operation) {
case "balance": {
  const result = await responseJson(await request("/openapi/v2/balance"));
  if (!Number.isInteger(result?.balance) || result.balance < 0) throw new Error("Invalid Meshy credit balance.");
  console.log(JSON.stringify({ balance: result.balance }));
  break;
}
case "create":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs create REQUEST.json");
  await createTask(args[0]);
  break;
case "create-retexture":
case "create-resize":
case "create-convert":
  if (args.length !== 1) throw new Error(`Usage: meshy-safe-api.mjs ${operation} REQUEST.json`);
  await createFollowup(operation.slice("create-".length), args[0]);
  break;
case "status":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs status TASK_ID");
  await status(args[0]);
  break;
case "task-metadata":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs task-metadata TASK_ID");
  await taskMetadata(args[0]);
  break;
case "download":
  if (args.length !== 2) throw new Error("Usage: meshy-safe-api.mjs download TASK_ID OUTPUT.glb");
  await download(args[0], args[1]);
  break;
case "create-remesh":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs create-remesh REQUEST.json");
  await createRemesh(args[0]);
  break;
case "remesh-status":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs remesh-status TASK_ID");
  await remeshStatus(args[0]);
  break;
case "remesh-metadata":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs remesh-metadata TASK_ID");
  await remeshMetadata(args[0]);
  break;
case "download-remesh":
  if (args.length !== 2) throw new Error("Usage: meshy-safe-api.mjs download-remesh TASK_ID OUTPUT.glb");
  await downloadRemesh(args[0], args[1]);
  break;
case "create-rig":
  if (args.length !== 2) throw new Error("Usage: meshy-safe-api.mjs create-rig MODEL.glb HEIGHT_METRES");
  await createRig(args[0], args[1]);
  break;
case "rig-status":
  if (args.length !== 1) throw new Error("Usage: meshy-safe-api.mjs rig-status TASK_ID");
  await rigStatus(args[0]);
  break;
case "download-rig":
  if (args.length !== 3) throw new Error("Usage: meshy-safe-api.mjs download-rig TASK_ID rigged|walking OUTPUT.glb");
  await downloadRig(args[0], args[1], args[2]);
  break;
default:
  throw new Error("Usage: meshy-safe-api.mjs balance|create|create-retexture|create-resize|create-convert|status|task-metadata|download|create-remesh|remesh-status|remesh-metadata|download-remesh|create-rig|rig-status|download-rig ...");
}
