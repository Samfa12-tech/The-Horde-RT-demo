import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, writeFileSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';

const cli = fileURLToPath(new URL('../meshy-safe-api.mjs', import.meta.url));
const mock = fileURLToPath(new URL('./meshy-fetch-mock.mjs', import.meta.url));
const api = 'https://api.meshy.ai/openapi/v2';
const signed = 'https://assets.meshy.ai/test.glb?signature=MOCK_SIGNED_SECRET';
const fake = 'MOCK_KEY_NOT_REAL';
const json = Buffer.from('{"asset":{"version":"2.0"}} ');
const glb = Buffer.alloc(20 + json.length);
glb.write('glTF'); glb.writeUInt32LE(2, 4); glb.writeUInt32LE(glb.length, 8);
glb.writeUInt32LE(json.length, 12); glb.writeUInt32LE(0x4e4f534a, 16); json.copy(glb, 20);
const task = (type, extra = {}) => ({id:'id-1', type, status:'SUCCEEDED', progress:100, created_at:1, started_at:2, finished_at:3, consumed_credits:5, task_error:null, input:{}, output:null, ...extra});
const get = body => ({url: `${api}/tasks/id-1`, body});
const post = (endpoint, payload, body = {id:'new-task',status:'PENDING',output:null}) => ({url:`${api}/${endpoint}`, method:'POST', payload, body, status:202});
const asset = (bytes = glb) => ({url:signed, bytes:bytes.toString('base64'), asset:true});
function run(args, calls, {payload, input, noKey=false, existing} = {}) {
  const dir = mkdtempSync(join(tmpdir(), 'meshy-mock-'));
  try {
    const req = join(dir,'request.json'), model = join(dir,'model.glb'), output = join(dir,'out.glb');
    if (payload !== undefined) writeFileSync(req, JSON.stringify(payload));
    if (input) writeFileSync(model,input);
    if (existing) writeFileSync(output,existing);
    // No inherited secrets, NODE_OPTIONS, or proxy configuration.
    const env = {PATH:process.env.PATH, MESHY_MOCK_CALLS:JSON.stringify(calls)};
    if (!noKey) env.MESHY_API_KEY = fake;
    const r = spawnSync(process.execPath,['--import',mock,cli,...args.map(x=>({REQ:req,MODEL:model,OUT:output}[x]??x))],{env,encoding:'utf8',timeout:5000});
    assert.ifError(r.error);
    assert.doesNotMatch(r.stdout+r.stderr,/MOCK_SIGNED_SECRET|MOCK_KEY_NOT_REAL|MOCK_ASSERTION_FAILURE/);
    let file; try {file=readFileSync(output);} catch(e) {if(e.code!=='ENOENT') throw e;}
    return {code:r.status, stdout:r.stdout,stderr:r.stderr,file};
  } finally {rmSync(dir,{recursive:true,force:true});}
}
function ok(r) {assert.equal(r.code,0,r.stderr);return JSON.parse(r.stdout);}
function bad(r, pattern) {assert.notEqual(r.code,0);assert.equal(r.stdout,'');assert.match(r.stderr,pattern);}
const status = {id:'id-1',type:'text-to-3d',status:'SUCCEEDED',progress:100,createdAt:1,startedAt:2,finishedAt:3,consumedCredits:5,errorCode:null};
test('balance retains JSON shape, GET only',()=>assert.deepEqual(ok(run(['balance'],[{url:`${api}/balance`,body:{balance:55,monthly_credits:20}}])),{balance:55}));
test('invalid balance fails closed',()=>bad(run(['balance'],[{url:`${api}/balance`,body:{balance:null}}]),/Invalid Meshy credit balance/));
test('missing key never calls fetch',()=>bad(run(['balance'],[],{noKey:true}),/MESHY_API_KEY/));
test('text creation reads id and submits exactly once',()=>{const payload={prompt:'chest',ai_model:'meshy-7.1',should_texture:false,target_formats:['glb']};assert.deepEqual(ok(run(['create','REQ'],[post('text-to-3d',payload)],{payload})),{taskId:'new-task'});});
test('legacy preview/refine and ambiguous paid settings rejected before POST',()=>{for(const payload of [{mode:'preview'},{mode:'refine',preview_task_id:'id-1'},{prompt:'x'},{ai_model:'meshy-7',should_texture:false},{should_texture:false,count:2},{texture_model:'meshy-7',texture_prompt:'a',texture_image_url:'b'}])bad(run(['create','REQ'],[],{payload}),/Legacy|explicit|Migrate|Only one|Choose/);});
test('all three paid followups require separate invocation',()=>{for(const [endpoint,payload] of [['retexture',{input_task_id:'id-1',texture_model:'meshy-7'}],['resize',{input_task_id:'id-1',origin_at:'bottom'}],['convert',{input_task_id:'id-1',target_formats:['glb']}]])assert.deepEqual(ok(run([`create-${endpoint}`,'REQ'],[post(endpoint,payload)],{payload})),{taskId:'new-task'});});
test('HTTP 402, 429 and 503 never retried; raw error body not exposed',()=>{const payload={should_texture:false,prompt:'x'};for(const code of [402,429,503])bad(run(['create','REQ'],[{...post('text-to-3d',payload,{message:fake}),status:code}],{payload}),new RegExp(`HTTP ${code}`));});
test('network error and missing task id never retried',()=>{const payload={should_texture:false,prompt:'x'};bad(run(['create','REQ'],[{...post('text-to-3d',payload),throw:true}],{payload}),/check task history/);bad(run(['create','REQ'],[post('text-to-3d',payload,{result:'legacy-only'})],{payload}),/no task id/);});
test('text status and metadata use unified read and input fields',()=>{const t=task('text-to-3d',{input:{prompt:'chest',ai_model:'meshy-7.1',should_remesh:false,texture_prompt:'wood',texture_resolution:'2k'},prompt:'wrong'});assert.deepEqual(ok(run(['status','id-1'],[get(t)])),status);assert.deepEqual(ok(run(['task-metadata','id-1'],[get(t)])),{id:'id-1',type:'text-to-3d',status:'SUCCEEDED',prompt:'chest',aiModel:'meshy-7.1',shouldRemesh:false,texturePrompt:'wood',textureImageResolution:'2k',createdAt:1,consumedCredits:5});});
test('pending status tolerates null output and timestamps',()=>{const t=task('text-to-3d',{status:'PENDING',progress:0,started_at:null,finished_at:null});assert.deepEqual(ok(run(['status','id-1'],[get(t)])),{...status,status:'PENDING',progress:0,startedAt:null,finishedAt:null});});
test('remesh submit preserves explicit formats and topology',()=>{const payload={input_task_id:'id-1',topology:'triangle',target_polycount:7000,target_formats:['glb','fbx']};assert.deepEqual(ok(run(['create-remesh','REQ'],[post('remesh',payload)],{payload})),{taskId:'new-task'});});
test('all removed remesh parameters fail before any paid request',()=>{for(const key of ['resize_height','resize_longest_side','origin_at','auto_size','convert_format_only','alpha_thumbnail'])bad(run(['create-remesh','REQ'],[],{payload:{input_task_id:'id-1',[key]:null}}),/explicit migration/);});
test('remesh status and metadata tolerate null output; read input fields',()=>{const t=task('remesh',{input:{target_polycount:7000,topology:'triangle'},output:{model_urls:{glb:signed}}});assert.deepEqual(ok(run(['remesh-status','id-1'],[get(t)])),{...status,type:'remesh',hasGlb:true});assert.deepEqual(ok(run(['remesh-metadata','id-1'],[get(t)])),{id:'id-1',type:'remesh',status:'SUCCEEDED',targetPolycount:7000,topology:'triangle',createdAt:1,consumedCredits:5});assert.equal(ok(run(['remesh-status','id-1'],[get({...t,output:null})])).hasGlb,false);});
test('rig submit keeps height and legacy bone names',()=>{const payload={model_url:`data:model/gltf-binary;base64,${glb.toString('base64')}`,height_meters:1.8,skeleton_template:'meshyrig',include_fingers:false};assert.deepEqual(ok(run(['create-rig','MODEL','1.8'],[post('rigging',payload)],{input:glb})),{taskId:'new-task'});});
test('invalid rig input and height rejected before POST',()=>{bad(run(['create-rig','MODEL','NaN'],[],{input:glb}),/height/);bad(run(['create-rig','MODEL','1.8'],[],{input:Buffer.from('not glb')}),/Invalid GLB/);});
const rig = task('rig',{output:{rigged_character_glb_url:signed,basic_animations:{walking_glb_url:signed,running_glb_url:null}}});
test('rig status uses output and reports failure code',()=>{const r=ok(run(['rig-status','id-1'],[get(rig)]));assert.equal(r.hasRiggedGlb,true);assert.equal(r.hasWalkingGlb,true);assert.equal(r.hasRunningGlb,false);const fail=ok(run(['rig-status','id-1'],[get(task('rig',{status:'FAILED',task_error:{code:'model_not_riggable'}}))]));assert.equal(fail.errorCode,'model_not_riggable');assert.equal(fail.hasRiggedGlb,false);});
test('all existing download variants retain SHA256, bytes, file and no auth on CDN',()=>{for(const [args,t,variant] of [[['download','id-1','OUT'],task('text-to-3d',{output:{model_urls:{glb:signed}}})],[['download-remesh','id-1','OUT'],task('remesh',{output:{model_urls:{glb:signed}}})],[['download-rig','id-1','rigged','OUT'],rig,'rigged'],[['download-rig','id-1','walking','OUT'],rig,'walking']]){const r=run(args,[get(t),asset()]);assert.deepEqual(ok(r),{taskId:'id-1',...(variant?{variant}:{}),file:'out.glb',bytes:glb.length,sha256:createHash('sha256').update(glb).digest('hex')});assert.deepEqual(r.file,glb);}});
test('failed/pending/null output, wrong type and unsupported variant cannot download',()=>{for(const t of [task('text-to-3d',{status:'FAILED'}),task('text-to-3d',{status:'PENDING'}),task('text-to-3d',{output:{model_urls:{glb:''}}})])bad(run(['download','id-1','OUT'],[get(t)]),/not a successful/);bad(run(['download-remesh','id-1','OUT'],[get(rig)]),/unexpected task/);bad(run(['download-rig','id-1','running','OUT'],[get(rig)]),/not a successful/);});
test('invalid or truncated GLB never overwrites existing file',()=>{const t=task('text-to-3d',{output:{model_urls:{glb:signed}}});const wrong=Buffer.from(glb);wrong.writeUInt32LE(999,12);for(const bytes of [Buffer.from('<html>'),glb.subarray(0,-1),wrong]){const existing=Buffer.from('keep');const r=run(['download','id-1','OUT'],[get(t),asset(bytes)],{existing});bad(r,/Invalid GLB/);assert.deepEqual(r.file,existing);}});
test('insecure URL and HTTP asset failures never write a file',()=>{const t=task('text-to-3d',{output:{model_urls:{glb:signed}}});bad(run(['download','id-1','OUT'],[get({...t,output:{model_urls:{glb:'http://assets.meshy.ai/test.glb'}}})]),/HTTPS/);const r=run(['download','id-1','OUT'],[get(t),{...asset(),status:403}]);bad(r,/HTTP 403/);assert.equal(r.file,undefined);});
