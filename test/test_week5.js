// Week 5 모듈 테스트
console.log('=== Week 5 테스트 ===\n');

// 1. events 모듈
console.log('1. EventEmitter 테스트');
const events = require('events');
const emitter = events.EventEmitter();
emitter.on('test', (msg) => console.log('  이벤트 수신:', msg));
emitter.emit('test', 'Hello!');

// 2. Buffer 모듈
console.log('\n2. Buffer 테스트');
const buffer = require('buffer');
const buf = buffer.alloc(10, 65);  // 'A'로 채움
console.log('  Buffer.alloc(10, 65):', buf.toString());
const buf2 = buffer.from('Hello');
console.log('  Buffer.from("Hello"):', buf2.toString());
console.log('  hex:', buf2.toString('hex'));

// 3. os 모듈
console.log('\n3. os 모듈 테스트');
const os = require('os');
console.log('  hostname:', os.hostname());
console.log('  platform:', os.platform());
console.log('  arch:', os.arch());
console.log('  homedir:', os.homedir());
console.log('  totalmem:', Math.round(os.totalmem() / 1024 / 1024), 'MB');
console.log('  freemem:', Math.round(os.freemem() / 1024 / 1024), 'MB');
console.log('  cpus:', os.cpus().length, '개');

// 4. crypto 모듈
console.log('\n4. crypto 모듈 테스트');
const crypto = require('crypto');
const hash = crypto.createHash('md5');
hash.update('hello');
console.log('  md5("hello"):', hash.digest('hex'));

const sha = crypto.createHash('sha256');
sha.update('hello');
console.log('  sha256("hello"):', sha.digest('hex'));

console.log('  UUID:', crypto.randomUUID());

// 5. child_process 모듈
console.log('\n5. child_process 테스트');
const cp = require('child_process');
const result = cp.execSync('echo "Hello from child_process!"');
console.log('  execSync:', result);

console.log('\n=== 모든 테스트 완료 ===');
