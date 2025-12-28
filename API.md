# kim-node API Reference

## 목차

- [console](#console)
- [fs](#fs)
- [path](#path)
- [os](#os)
- [http](#http)
- [net](#net)
- [buffer](#buffer)
- [events](#events)
- [crypto](#crypto)
- [child_process](#child_process)
- [url](#url)
- [querystring](#querystring)
- [util](#util)
- [assert](#assert)
- [worker_threads](#worker_threads)
- [cluster](#cluster)
- [zlib](#zlib)
- [vm](#vm)
- [dns](#dns)
- [better-sqlite3](#better-sqlite3)

---

## console

```javascript
console.log(...args)      // 출력
console.error(...args)    // 에러 출력
console.warn(...args)     // 경고 출력
console.info(...args)     // 정보 출력
console.time(label)       // 타이머 시작
console.timeEnd(label)    // 타이머 종료
```

---

## fs

파일시스템 모듈 (동기 API)

```javascript
const fs = require('fs');

// 읽기
fs.readFileSync(path, encoding?)  // 파일 읽기
fs.readdirSync(path)              // 디렉토리 목록
fs.statSync(path)                 // 파일 정보
fs.existsSync(path)               // 존재 확인

// 쓰기
fs.writeFileSync(path, data, encoding?)  // 파일 쓰기
fs.appendFileSync(path, data)            // 파일 추가
fs.mkdirSync(path, options?)             // 디렉토리 생성
fs.unlinkSync(path)                      // 파일 삭제
fs.rmdirSync(path)                       // 디렉토리 삭제
fs.renameSync(oldPath, newPath)          // 이름 변경
fs.copyFileSync(src, dest)               // 파일 복사

// stat 객체
stat.isFile()
stat.isDirectory()
stat.size
stat.mtime
```

---

## path

경로 처리

```javascript
const path = require('path');

path.join(...paths)         // 경로 결합
path.resolve(...paths)      // 절대 경로
path.dirname(path)          // 디렉토리명
path.basename(path, ext?)   // 파일명
path.extname(path)          // 확장자
path.normalize(path)        // 정규화
path.isAbsolute(path)       // 절대경로 여부
path.relative(from, to)     // 상대 경로
path.parse(path)            // 경로 파싱
path.format(obj)            // 경로 생성
path.sep                    // 구분자 ('/')
path.delimiter              // PATH 구분자 (':')
```

---

## os

시스템 정보

```javascript
const os = require('os');

os.platform()       // 'linux', 'darwin', 'win32'
os.arch()           // 'x64', 'arm64'
os.hostname()       // 호스트명
os.type()           // 'Linux', 'Darwin'
os.release()        // 커널 버전
os.uptime()         // 가동 시간 (초)
os.totalmem()       // 전체 메모리 (bytes)
os.freemem()        // 여유 메모리 (bytes)
os.cpus()           // CPU 정보 배열
os.loadavg()        // 로드 평균 [1, 5, 15분]
os.homedir()        // 홈 디렉토리
os.tmpdir()         // 임시 디렉토리
os.userInfo()       // 사용자 정보
os.networkInterfaces()  // 네트워크 인터페이스
os.EOL              // 줄바꿈 문자
```

---

## http

HTTP 서버/클라이언트

```javascript
const http = require('http');

// 서버
const server = http.createServer((req, res) => {
  // req: { method, url, headers }
  res.writeHead(statusCode, headers)
  res.write(data)
  res.end(data?)
});
server.listen(port, callback?)
server.close()

// 클라이언트
http.request(options, callback)
http.get(url, callback)

// options: { hostname, port, path, method, headers }
```

---

## net

TCP 소켓

```javascript
const net = require('net');

// 서버
const server = net.createServer((socket) => {
  socket.on('data', (data) => {});
  socket.on('end', () => {});
  socket.write(data);
  socket.end();
});
server.listen(port);

// 클라이언트
const client = net.createConnection({ host, port }, () => {
  client.write(data);
});
```

---

## buffer

바이너리 데이터

```javascript
const Buffer = require('buffer').Buffer;

Buffer.alloc(size, fill?)       // 새 버퍼
Buffer.from(string, encoding?)  // 문자열에서
Buffer.from(array)              // 배열에서
Buffer.concat(buffers)          // 버퍼 결합

buf.toString(encoding?)         // 문자열 변환
buf.length                      // 길이
buf.slice(start, end?)          // 부분 추출
buf.copy(target, targetStart?)  // 복사
buf.write(string, offset?)      // 쓰기
buf.readUInt8(offset)           // 읽기
buf.writeUInt8(value, offset)   // 쓰기
```

---

## events

이벤트 이미터

```javascript
const EventEmitter = require('events');

class MyEmitter extends EventEmitter {}
const emitter = new MyEmitter();

emitter.on(event, listener)       // 리스너 등록
emitter.once(event, listener)     // 1회성 리스너
emitter.emit(event, ...args)      // 이벤트 발생
emitter.off(event, listener)      // 리스너 제거
emitter.removeAllListeners(event?)
emitter.listenerCount(event)
```

---

## crypto

암호화

```javascript
const crypto = require('crypto');

// 해시
crypto.createHash('sha256').update(data).digest('hex')
crypto.createHash('md5').update(data).digest('hex')
crypto.createHash('sha1').update(data).digest('hex')

// HMAC
crypto.createHmac('sha256', key).update(data).digest('hex')

// 랜덤
crypto.randomBytes(size)          // 랜덤 바이트
crypto.randomUUID()               // UUID v4

// AES 암호화
const cipher = crypto.createCipher('aes-256-cbc', key);
cipher.update(data) + cipher.final()

const decipher = crypto.createDecipher('aes-256-cbc', key);
decipher.update(encrypted) + decipher.final()
```

---

## child_process

프로세스 실행

```javascript
const { exec, execSync, spawn } = require('child_process');

// 동기 실행
const result = execSync('ls -la', { encoding: 'utf8' });

// 비동기 실행
exec('ls -la', (error, stdout, stderr) => {});

// spawn
const child = spawn('ls', ['-la']);
child.stdout.on('data', (data) => {});
child.on('close', (code) => {});
```

---

## url

URL 파싱

```javascript
const url = require('url');

// URL 파싱
const parsed = url.parse('http://example.com:8080/path?query=1');
// { protocol, host, hostname, port, pathname, search, query, hash }

// URL 생성
url.format({ protocol: 'http', hostname: 'example.com', pathname: '/path' })

// URL 결합
url.resolve('http://example.com/a/', '../b')
```

---

## querystring

쿼리스트링 파싱

```javascript
const qs = require('querystring');

qs.parse('foo=bar&baz=qux')     // { foo: 'bar', baz: 'qux' }
qs.stringify({ foo: 'bar' })    // 'foo=bar'
qs.escape(str)                  // URL 인코딩
qs.unescape(str)                // URL 디코딩
```

---

## util

유틸리티

```javascript
const util = require('util');

util.format('%s %d', 'foo', 42)  // 문자열 포맷
util.inspect(obj, options?)      // 객체 출력
util.promisify(fn)               // Promise 변환
util.types.isDate(val)           // 타입 체크
util.types.isRegExp(val)
util.types.isArray(val)
```

---

## assert

테스트 단언

```javascript
const assert = require('assert');

assert(value)                    // truthy 확인
assert.ok(value)                 // truthy 확인
assert.equal(actual, expected)   // == 비교
assert.strictEqual(a, b)         // === 비교
assert.deepEqual(a, b)           // 깊은 비교
assert.notEqual(a, b)
assert.throws(fn, error?)        // 예외 발생 확인
assert.doesNotThrow(fn)
assert.fail(message?)            // 실패
```

---

## worker_threads

멀티스레드

```javascript
const { Worker, isMainThread, parentPort, workerData } = require('worker_threads');

if (isMainThread) {
  // 메인 스레드
  const worker = new Worker('./worker.js', { workerData: { num: 42 } });
  worker.on('message', (msg) => console.log(msg));
  worker.on('exit', (code) => {});
} else {
  // 워커 스레드
  console.log(workerData);  // { num: 42 }
  parentPort.postMessage('done');
}
```

---

## cluster

클러스터 (멀티프로세스)

```javascript
const cluster = require('cluster');
const os = require('os');

if (cluster.isMaster) {
  const numCPUs = os.cpus().length;
  for (let i = 0; i < numCPUs; i++) {
    cluster.fork();
  }
  cluster.on('exit', (worker, code) => {
    console.log(`Worker ${worker.id} exited`);
  });
} else {
  // 워커 프로세스
  require('./server.js');
}
```

---

## zlib

압축

```javascript
const zlib = require('zlib');

// gzip 압축/해제
const compressed = zlib.gzipSync(data);
const decompressed = zlib.gunzipSync(compressed);

// deflate 압축/해제
const deflated = zlib.deflateSync(data);
const inflated = zlib.inflateSync(deflated);

// CRC32
const checksum = zlib.crc32(data);
```

---

## vm

스크립트 격리 실행

```javascript
const vm = require('vm');

// 컨텍스트 생성
const context = vm.createContext({ x: 10, console });

// 컨텍스트에서 실행
const result = vm.runInContext('x + 5', context);  // 15

// 새 컨텍스트에서 실행
vm.runInNewContext('y = x * 2', { x: 10 });

// 컨텍스트 확인
vm.isContext(context);  // true
```

---

## dns

DNS 조회

```javascript
const dns = require('dns');

// IP 조회
dns.lookup('google.com', (err, address, family) => {});
dns.lookup('google.com', { family: 4 })  // IPv4만
dns.lookup('google.com', { all: true })  // 모든 주소

// DNS 레코드 조회
dns.resolve('google.com', 'A')     // A 레코드
dns.resolve4('google.com')         // IPv4
dns.resolve6('google.com')         // IPv6

// 역방향 조회
dns.reverse('8.8.8.8')

// DNS 서버 설정
dns.getServers()
dns.setServers(['8.8.8.8', '1.1.1.1'])
```

---

## better-sqlite3

SQLite 데이터베이스

```javascript
const Database = require('better-sqlite3');

// 연결
const db = new Database('./database.db');
const db = new Database(':memory:');  // 메모리 DB
const db = new Database('./db.db', { readonly: true });

// DDL
db.exec('CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT)');

// INSERT
db.exec("INSERT INTO users (name) VALUES ('kim')");
const stmt = db.prepare('INSERT INTO users (name) VALUES (?)');
stmt.run('lee');

// SELECT
const row = db.prepare('SELECT * FROM users WHERE id = ?').get(1);
const rows = db.prepare('SELECT * FROM users').all();

// 트랜잭션
const insert = db.prepare('INSERT INTO users (name) VALUES (?)');
const insertMany = db.transaction((names) => {
  for (const name of names) insert.run(name);
});
insertMany(['a', 'b', 'c']);

// 닫기
db.close();
```

---

## 전역 객체

```javascript
// 타이머
setTimeout(fn, ms)
setInterval(fn, ms)
clearTimeout(id)
clearInterval(id)

// 모듈
require(module)
module.exports
exports

// 경로
__filename
__dirname

// process
process.argv
process.env
process.cwd()
process.exit(code?)
process.pid
process.platform
```
