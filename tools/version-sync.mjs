import {existsSync, readFileSync, writeFileSync} from 'node:fs';

const root = new URL('../', import.meta.url);
const pkg = new URL('package.json', root);
const readme = new URL('README.md', root);
const site = new URL('../../../docs-site/', root);
const page = new URL('static/firmware-versions/syndrm.json', site);
const manifest = readFileSync(pkg, 'utf8');
const current = JSON.parse(manifest).version;
const valid = /^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$/;
const check = process.argv[2] === '--check' && process.argv.length === 3;
const args = check ? [current] : process.argv.slice(2);
if (!valid.test(current) || args.length > 1 || (args.length && !valid.test(args[0]))) {
  throw Error('Expected npm run version:sync [-- MAJOR.MINOR.PATCH]');
}
const version = args[0] ?? current.replace(/\d+$/, n => String(BigInt(n) + 1n));
if (('SynDRM ' + version).length >= 32) throw Error('Version exceeds the SMK header field');
const markdown = readFileSync(readme, 'utf8');
const badge = /(?<=img\.shields\.io\/badge\/Version-)\d+\.\d+\.\d+(?=-orange)/g;
if (markdown.match(badge)?.length !== 1) throw Error('Expected one README version badge');
const updated = manifest.replace(/("version"\s*:\s*")[^"]+"/, '$1' + version + '"');
if (JSON.parse(updated).version !== version) throw Error('Cannot locate package version');

const hosted = existsSync(new URL('firmware-ui/simple-update.js', site));
if (check) {
  if (markdown.replace(badge, version) !== markdown || (hosted && JSON.parse(readFileSync(page, 'utf8')) !== version))
    throw Error('Version mismatch. Run npm run version:sync -- ' + version);
  process.exit(0);
}
if (hosted) {
  const previous = readFileSync(page, 'utf8');
  if (JSON.parse(previous) !== version) writeFileSync(page, JSON.stringify(version) + '\n');
}
if (current !== version) writeFileSync(pkg, updated);
const next = markdown.replace(badge, version);
if (next !== markdown) writeFileSync(readme, next);
console.log('syndrm', current, '->', version, hosted ? '(docs synchronized)' : '(standalone, docs skipped)');
