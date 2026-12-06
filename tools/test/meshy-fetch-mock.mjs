// CLI subprocess preload: replaces fetch completely, never calls network.
import assert from 'node:assert/strict';
const calls = JSON.parse(process.env.MESHY_MOCK_CALLS);
let index = 0;
function fail() {process.stderr.write('MOCK_ASSERTION_FAILURE\n');process.exit(91);}
process.on('exit',()=>{if(index!==calls.length) {process.stderr.write('MOCK_ASSERTION_FAILURE: unused request\n');process.exitCode=91;}});
globalThis.fetch = async (url, options = {}) => {
  const expected = calls[index++];
  try {
    assert.ok(expected);
    assert.equal(url,expected.url);
    assert.equal(options.method??'GET',expected.method??'GET');
    assert.equal(options.redirect,'error');
    const headers = new Headers(options.headers);
    if(expected.asset) assert.equal(headers.has('authorization'),false);
    else assert.equal(headers.get('authorization'),'Bearer MOCK_KEY_NOT_REAL');
    if(expected.method==='POST') {
      assert.equal(headers.get('content-type'),'application/json');
      assert.deepEqual(JSON.parse(options.body),expected.payload);
    } else assert.equal(options.body,undefined);
  } catch {fail();}
  if(expected.throw) throw new Error('MOCK_KEY_NOT_REAL');
  return new Response(expected.bytes!==undefined ? Buffer.from(expected.bytes,'base64') : JSON.stringify(expected.body), {status:expected.status??200});
};
