const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');

const root = path.resolve(__dirname, '..');
const file = path.join(root, 'build/artifacts/Scripts/AozoraPowerArmorManager.pex');
const bytes = fs.readFileSync(file);
if (bytes.length < 20 || bytes.readUInt32LE(0) !== 0xfa57c0de || bytes.readUInt16LE(6) !== 2) {
  throw Error('Expected a Fallout 4 PEX file.');
}
let cursor = 16;
function u16() {
  if (cursor + 2 > bytes.length) throw Error('Truncated PEX header/string table.');
  const value = bytes.readUInt16LE(cursor);
  cursor += 2;
  return value;
}
function string() {
  const length = u16();
  if (cursor + length > bytes.length) throw Error('Truncated PEX string.');
  const result = bytes.toString('utf8', cursor, cursor + length);
  cursor += length;
  return result;
}
for (let i = 0; i < 3; i++) string(); // Source, user and machine header strings.
const count = u16();
const strings = Array.from({length: count}, string);
const expected = [
  ['aiFrameID', 'Int'], ['abDeploy', 'Bool']
];
const name = 'PlayInstituteBurstByID';
function verifySignature(name, expected) {
const matches = [];
const at = offset => strings[bytes.readUInt16LE(offset)]?.toLowerCase();
// This deliberately inspects only this known function header, not arbitrary PEX
// bytecode: name/return/doc/user-flags/function-flags/count/parameter table.
for (let offset = cursor; offset + 13 + expected.length * 4 <= bytes.length; offset++) {
  if (at(offset) !== name.toLowerCase() || at(offset + 2) !== 'int' ||
      bytes.readUInt16LE(offset + 4) >= count || bytes.readUInt32LE(offset + 6) !== 0 ||
      bytes[offset + 10] !== 1 || bytes.readUInt16LE(offset + 11) !== expected.length) continue;
  if (expected.every(([param, type], i) => at(offset + 13 + i * 4) === param.toLowerCase() &&
      at(offset + 15 + i * 4) === type.toLowerCase())) matches.push(offset);
}
if (matches.length !== 1) {
  throw Error('Compiled Global Int signature mismatch for ' + name);
}
}
verifySignature(name, expected);
const readParams = [['aiToken','Int'],['aiEpoch','Int'],['aiFrameID','Int'],['abPreflight','Bool']];
verifySignature('ReadPrimaryDeployment', readParams);
console.log('PASS: compiled primary deployment read signature verified (Int, Int, Int, Bool).');
const report = {
  function: name, returnType: 'Int', global: true,
  parameters: expected.map(([name, type]) => ({name, type})),
  pexSHA256: crypto.createHash('sha256').update(bytes).digest('hex'),
  primaryRead: {function: 'ReadPrimaryDeployment', parameters: readParams},
  compiledSignatureVerified: true, gameTested: false
};
fs.writeFileSync(path.join(root, 'build/rift-bridge-validation.json'), JSON.stringify(report, null, 2) + '\n');
console.log('PASS: compiled PEX Institute burst bridge uses scalar parameters and an Int result.');
