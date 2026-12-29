const fs=require('fs'),assert=require('assert'),crypto=require('crypto'),vm=require('vm'),path=require('path');
const html=fs.readFileSync(path.join(__dirname,'../web/Dashboard.html'),'utf8');
const code=html.slice(html.indexOf('function matterQrMatrix('),html.indexOf('function renderMatterQr('));
const matrix=vm.runInNewContext(code+'\nmatterQrMatrix');
const hashes={
 'MT:M5L90MP500K64J00000':'9926a93f86f42cfdcf28dcdf078aea3ced7130557f84a6f8634cecad67cca056',
 'MT:0000000000000000000':'d62f1be67fadd7e7f61fc8fc8526dea08f2703ca5f9da757c1c409ef04a68a0b',
 'MT:ABCDEFGHIJKLMNO.-12':'0b5be6b04be607f8c587928d4b68d35f3debde21c42aa8dcb7896aeb6e9214f9'
};
// SHA-256 fixtures of independent Nayuki QR Code Generator Python outputs,
// version 2, ECC M, alphanumeric, mask 0, no error-level boosting.
for(const [payload,hash] of Object.entries(hashes)){
 const m=matrix(payload);assert.equal(m.length,25);assert(m.every(row=>row.length===25));
 assert.equal(crypto.createHash('sha256').update(m.flat().join('')).digest('hex'),hash);
}
assert.equal(matrix('bad code'),null);
console.log('PASS: browser QR matrices exactly match independent reference for three payloads');
