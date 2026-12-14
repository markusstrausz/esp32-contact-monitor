const assert = require('assert');
const fs = require('fs');
const path = require('path');
const vm = require('vm');

const rootDir = path.join(__dirname, '..', '..');
const templatesSource = fs.readFileSync(path.join(rootDir, 'src', 'WebTemplates.cpp'), 'utf8');
const webUiSource = fs.readFileSync(path.join(rootDir, 'src', 'WebUI.cpp'), 'utf8');

function extractTemplate(name) {
  const rx = new RegExp(`const char ${name}\\[\\] = R"rawliteral\\(([\\s\\S]*?)\\)rawliteral";`);
  const m = templatesSource.match(rx);
  assert(m, `Template ${name} not found in src/WebTemplates.cpp`);
  return m[1];
}

function testHtmlAndJsIntegrity() {
  const loginHtml = extractTemplate('kLoginHtml');
  const mainHtml = extractTemplate('kMainHtml');
  const changePwdHtml = extractTemplate('kChangePwdHtml');

  for (const [name, html] of [['kLoginHtml', loginHtml], ['kMainHtml', mainHtml], ['kChangePwdHtml', changePwdHtml]]) {
    const scripts = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]);
    scripts.forEach((script, idx) => {
      const sanitized = script.replace(/%[A-Z0-9_]+%/g, 'placeholder');
      new vm.Script(sanitized, { filename: `${name}_script_${idx}.js` });
    });
  }

  const allIds = [...mainHtml.matchAll(/\bid=["']([^"']+)["']/g)].map(m => m[1]);
  const idSet = new Set(allIds);
  const duplicates = [...new Set(allIds.filter((id, i) => allIds.indexOf(id) !== i))];
  assert.deepStrictEqual(duplicates, [], `Duplicate HTML IDs in kMainHtml: ${duplicates.join(', ')}`);

  const mainScripts = [...mainHtml.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(m => m[1]).join('\n');
  const referencedIds = [...new Set([...mainScripts.matchAll(/getElementById\(["']([^"']+)["']\)/g)].map(m => m[1]))];
  const missingIds = referencedIds.filter(id => !idSet.has(id));
  assert.deepStrictEqual(missingIds, [], `Missing DOM element IDs referenced in JS: ${missingIds.join(', ')}`);

  const placeholders = [...new Set([
    ...[...loginHtml.matchAll(/%([A-Z0-9_]{3,})%/g)].map(m => m[1]),
    ...[...mainHtml.matchAll(/%([A-Z0-9_]{3,})%/g)].map(m => m[1]),
    ...[...changePwdHtml.matchAll(/%([A-Z0-9_]{3,})%/g)].map(m => m[1]),
  ])];
  for (const ph of placeholders) {
    if (ph.startsWith('IN2_SYM_') || ph.startsWith('IN3_SYM_')) continue;
    assert(webUiSource.includes(`"${ph}"`), `Template placeholder %${ph}% has no resolver entry in WebUI.cpp`);
  }
}

async function testApiFetchQueue() {
  const mainHtml = extractTemplate('kMainHtml');
  const match = mainHtml.match(/var apiChain = Promise\.resolve\(\);[\s\S]*?(?=var camLive =)/);
  assert(match, 'apiFetch not found in kMainHtml');

  let fetchImpl;
  const redirects = [];
  const context = {
    fetch: (...args) => fetchImpl(...args),
    setTimeout: (callback) => setTimeout(callback, 0),
    window: { location: { replace: (url) => redirects.push(url) } },
  };
  vm.createContext(context);
  vm.runInContext(match[0], context);

  let calls = 0;
  fetchImpl = async () => {
    if (++calls === 1) throw new Error('network');
    return { status: 200 };
  };
  const first = context.apiFetch('/events');
  const second = context.apiFetch('/status');
  await Promise.race([
    Promise.all([first, second]),
    new Promise((_, reject) => setTimeout(() => reject(new Error('request queue stalled')), 1000)),
  ]);
  assert.strictEqual(calls, 3);

  calls = 0;
  fetchImpl = async () => { ++calls; throw new Error('network'); };
  await assert.rejects(context.apiFetch('/send', { method: 'POST' }), /network/);
  assert.strictEqual(calls, 1, 'POST must not be replayed');

  calls = 0;
  fetchImpl = async () => { ++calls; return { status: 401 }; };
  await assert.rejects(context.apiFetch('/events'), /401/);
  assert.strictEqual(calls, 1);
  assert.deepStrictEqual(redirects, ['/']);

  fetchImpl = async () => ({ status: 200 });
  assert.strictEqual((await context.apiFetch('/status')).status, 200);
}

async function run() {
  testHtmlAndJsIntegrity();
  await testApiFetchQueue();
  console.log('Web request queue and UI template integrity tests passed');
}

run().catch(error => { console.error(error); process.exitCode = 1; });
