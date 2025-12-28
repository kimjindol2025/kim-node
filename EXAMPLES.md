# kim-node 예제 코드

## 목차

1. [기본 예제](#기본-예제)
2. [HTTP 서버](#http-서버)
3. [REST API 서버](#rest-api-서버)
4. [SQLite CRUD](#sqlite-crud)
5. [시스템 모니터링](#시스템-모니터링)
6. [파일 처리](#파일-처리)
7. [클러스터 서버](#클러스터-서버)
8. [워커 스레드](#워커-스레드)
9. [데이터 압축](#데이터-압축)
10. [암호화](#암호화)

---

## 기본 예제

### Hello World
```javascript
console.log('Hello from kim-node!');
```

### 타이머
```javascript
console.log('시작');

setTimeout(() => {
  console.log('3초 후 실행');
}, 3000);

let count = 0;
const timer = setInterval(() => {
  count++;
  console.log('카운트:', count);
  if (count >= 5) {
    clearInterval(timer);
    console.log('종료');
  }
}, 1000);
```

---

## HTTP 서버

### 기본 HTTP 서버
```javascript
const http = require('http');

const server = http.createServer((req, res) => {
  console.log(`${req.method} ${req.url}`);

  res.writeHead(200, { 'Content-Type': 'text/plain; charset=utf-8' });
  res.end('안녕하세요, kim-node입니다!');
});

server.listen(3000, () => {
  console.log('서버 시작: http://localhost:3000');
});

// 이벤트 루프 유지
setInterval(() => {}, 1000);
```

### JSON 응답
```javascript
const http = require('http');

http.createServer((req, res) => {
  const data = {
    message: 'Hello',
    timestamp: Date.now(),
    runtime: 'kim-node'
  };

  res.writeHead(200, { 'Content-Type': 'application/json' });
  res.end(JSON.stringify(data, null, 2));
}).listen(3000);

setInterval(() => {}, 1000);
```

---

## REST API 서버

### 간단한 REST API
```javascript
const http = require('http');
const url = require('url');

// 인메모리 데이터
const users = [
  { id: 1, name: 'Kim' },
  { id: 2, name: 'Lee' }
];

function parseBody(req, callback) {
  let body = '';
  req.on('data', chunk => body += chunk);
  req.on('end', () => {
    try {
      callback(null, body ? JSON.parse(body) : {});
    } catch (e) {
      callback(e);
    }
  });
}

http.createServer((req, res) => {
  const parsed = url.parse(req.url, true);
  const path = parsed.pathname;

  res.setHeader('Content-Type', 'application/json');
  res.setHeader('Access-Control-Allow-Origin', '*');

  // GET /users
  if (req.method === 'GET' && path === '/users') {
    res.end(JSON.stringify(users));
    return;
  }

  // GET /users/:id
  if (req.method === 'GET' && path.startsWith('/users/')) {
    const id = parseInt(path.split('/')[2]);
    const user = users.find(u => u.id === id);
    if (user) {
      res.end(JSON.stringify(user));
    } else {
      res.writeHead(404);
      res.end(JSON.stringify({ error: 'Not found' }));
    }
    return;
  }

  // POST /users
  if (req.method === 'POST' && path === '/users') {
    parseBody(req, (err, body) => {
      if (err) {
        res.writeHead(400);
        res.end(JSON.stringify({ error: 'Invalid JSON' }));
        return;
      }
      const newUser = {
        id: users.length + 1,
        name: body.name
      };
      users.push(newUser);
      res.writeHead(201);
      res.end(JSON.stringify(newUser));
    });
    return;
  }

  // 404
  res.writeHead(404);
  res.end(JSON.stringify({ error: 'Not found' }));

}).listen(3000, () => {
  console.log('REST API: http://localhost:3000');
});

setInterval(() => {}, 1000);
```

---

## SQLite CRUD

### 사용자 관리 API
```javascript
const http = require('http');
const Database = require('better-sqlite3');

const db = new Database('./users.db');

// 테이블 생성
db.exec(`
  CREATE TABLE IF NOT EXISTS users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    email TEXT UNIQUE,
    created_at TEXT DEFAULT (datetime('now'))
  )
`);

// Prepared statements
const insertUser = db.prepare('INSERT INTO users (name, email) VALUES (?, ?)');
const getUsers = db.prepare('SELECT * FROM users ORDER BY id DESC');
const getUser = db.prepare('SELECT * FROM users WHERE id = ?');
const deleteUser = db.prepare('DELETE FROM users WHERE id = ?');

function getPath(url) {
  const idx = url.indexOf('?');
  return idx > -1 ? url.substring(0, idx) : url;
}

function parseBody(req, callback) {
  let body = '';
  req.on('data', chunk => body += chunk);
  req.on('end', () => {
    try { callback(null, JSON.parse(body)); }
    catch (e) { callback(e); }
  });
}

http.createServer((req, res) => {
  res.setHeader('Content-Type', 'application/json');
  const path = getPath(req.url);

  // GET /users
  if (req.method === 'GET' && path === '/users') {
    res.end(JSON.stringify(getUsers.all()));
    return;
  }

  // GET /users/:id
  if (req.method === 'GET' && path.startsWith('/users/')) {
    const id = parseInt(path.split('/')[2]);
    const user = getUser.get(id);
    if (user) {
      res.end(JSON.stringify(user));
    } else {
      res.writeHead(404);
      res.end(JSON.stringify({ error: 'User not found' }));
    }
    return;
  }

  // POST /users
  if (req.method === 'POST' && path === '/users') {
    parseBody(req, (err, body) => {
      if (err) {
        res.writeHead(400);
        res.end(JSON.stringify({ error: 'Invalid JSON' }));
        return;
      }
      try {
        const result = insertUser.run(body.name, body.email);
        res.writeHead(201);
        res.end(JSON.stringify({ id: result.lastInsertRowid }));
      } catch (e) {
        res.writeHead(400);
        res.end(JSON.stringify({ error: e.message }));
      }
    });
    return;
  }

  // DELETE /users/:id
  if (req.method === 'DELETE' && path.startsWith('/users/')) {
    const id = parseInt(path.split('/')[2]);
    const result = deleteUser.run(id);
    if (result.changes > 0) {
      res.end(JSON.stringify({ deleted: true }));
    } else {
      res.writeHead(404);
      res.end(JSON.stringify({ error: 'User not found' }));
    }
    return;
  }

  res.writeHead(404);
  res.end(JSON.stringify({ error: 'Not found' }));

}).listen(3000, () => {
  console.log('SQLite API: http://localhost:3000');
});

setInterval(() => {}, 1000);
```

---

## 시스템 모니터링

### 서버 상태 API
```javascript
const http = require('http');
const os = require('os');

// CPU 사용률 계산
let lastCpuInfo = os.cpus();

function getCpuUsage() {
  const cpus = os.cpus();
  let totalIdle = 0, totalTick = 0;
  let lastTotalIdle = 0, lastTotalTick = 0;

  for (let i = 0; i < cpus.length; i++) {
    for (const type in cpus[i].times) {
      totalTick += cpus[i].times[type];
    }
    totalIdle += cpus[i].times.idle;

    if (lastCpuInfo[i]) {
      for (const type in lastCpuInfo[i].times) {
        lastTotalTick += lastCpuInfo[i].times[type];
      }
      lastTotalIdle += lastCpuInfo[i].times.idle;
    }
  }

  lastCpuInfo = cpus;
  const idleDiff = totalIdle - lastTotalIdle;
  const totalDiff = totalTick - lastTotalTick;

  return totalDiff > 0 ? ((1 - idleDiff / totalDiff) * 100).toFixed(1) : '0';
}

function formatBytes(bytes) {
  const gb = bytes / (1024 * 1024 * 1024);
  return gb.toFixed(2) + ' GB';
}

http.createServer((req, res) => {
  res.writeHead(200, { 'Content-Type': 'application/json' });

  const stats = {
    hostname: os.hostname(),
    platform: os.platform(),
    arch: os.arch(),
    cpu: {
      model: os.cpus()[0].model,
      cores: os.cpus().length,
      usage: getCpuUsage() + '%',
      loadAvg: os.loadavg()
    },
    memory: {
      total: formatBytes(os.totalmem()),
      free: formatBytes(os.freemem()),
      usage: ((1 - os.freemem() / os.totalmem()) * 100).toFixed(1) + '%'
    },
    uptime: os.uptime(),
    runtime: 'kim-node'
  };

  res.end(JSON.stringify(stats, null, 2));
}).listen(3000);

setInterval(() => {}, 1000);
```

---

## 파일 처리

### 파일 탐색기
```javascript
const fs = require('fs');
const path = require('path');

function listDir(dirPath, indent = '') {
  const items = fs.readdirSync(dirPath);

  for (const item of items) {
    const fullPath = path.join(dirPath, item);
    const stat = fs.statSync(fullPath);

    if (stat.isDirectory()) {
      console.log(indent + '📁 ' + item + '/');
      listDir(fullPath, indent + '  ');
    } else {
      const size = stat.size > 1024
        ? (stat.size / 1024).toFixed(1) + 'KB'
        : stat.size + 'B';
      console.log(indent + '📄 ' + item + ' (' + size + ')');
    }
  }
}

listDir('.');
```

### 설정 파일 관리
```javascript
const fs = require('fs');

const CONFIG_FILE = './config.json';

function loadConfig() {
  if (fs.existsSync(CONFIG_FILE)) {
    const data = fs.readFileSync(CONFIG_FILE, 'utf8');
    return JSON.parse(data);
  }
  return {};
}

function saveConfig(config) {
  fs.writeFileSync(CONFIG_FILE, JSON.stringify(config, null, 2));
}

// 사용
const config = loadConfig();
config.lastRun = new Date().toISOString();
config.version = '1.0.0';
saveConfig(config);

console.log('Config saved:', config);
```

---

## 클러스터 서버

### 멀티코어 HTTP 서버
```javascript
const cluster = require('cluster');
const http = require('http');
const os = require('os');

if (cluster.isMaster) {
  const numCPUs = os.cpus().length;
  console.log(`마스터 프로세스 ${process.pid} 시작`);
  console.log(`${numCPUs}개 워커 생성 중...`);

  for (let i = 0; i < numCPUs; i++) {
    cluster.fork();
  }

  cluster.on('exit', (worker, code, signal) => {
    console.log(`워커 ${worker.id} 종료 (code: ${code})`);
    // 워커 재시작
    cluster.fork();
  });

} else {
  http.createServer((req, res) => {
    res.writeHead(200);
    res.end(`워커 ${cluster.worker.id} 응답\n`);
  }).listen(3000);

  console.log(`워커 ${cluster.worker.id} (PID: ${process.pid}) 시작`);
  setInterval(() => {}, 1000);
}
```

---

## 워커 스레드

### 무거운 계산 분리
```javascript
// main.js
const { Worker, isMainThread } = require('worker_threads');

if (isMainThread) {
  console.log('메인 스레드에서 워커 생성');

  const worker = new Worker('./worker.js', {
    workerData: { n: 40 }
  });

  worker.on('message', (result) => {
    console.log('피보나치 결과:', result);
  });

  worker.on('exit', (code) => {
    console.log('워커 종료, code:', code);
  });
}

// worker.js
const { parentPort, workerData } = require('worker_threads');

function fibonacci(n) {
  if (n <= 1) return n;
  return fibonacci(n - 1) + fibonacci(n - 2);
}

const result = fibonacci(workerData.n);
parentPort.postMessage(result);
```

---

## 데이터 압축

### gzip 압축/해제
```javascript
const zlib = require('zlib');
const fs = require('fs');

// 데이터 압축
const original = 'Hello '.repeat(1000);
const compressed = zlib.gzipSync(original);

console.log('원본 크기:', original.length);
console.log('압축 크기:', compressed.length);
console.log('압축률:', ((1 - compressed.length / original.length) * 100).toFixed(1) + '%');

// 압축 해제
const decompressed = zlib.gunzipSync(compressed);
console.log('해제 후:', decompressed.toString().length);

// 파일 압축
const fileData = fs.readFileSync('./large-file.txt');
const compressedFile = zlib.gzipSync(fileData);
fs.writeFileSync('./large-file.txt.gz', compressedFile);
```

---

## 암호화

### 해시 및 암호화
```javascript
const crypto = require('crypto');

// SHA256 해시
const hash = crypto.createHash('sha256')
  .update('password123')
  .digest('hex');
console.log('SHA256:', hash);

// MD5 해시
const md5 = crypto.createHash('md5')
  .update('hello')
  .digest('hex');
console.log('MD5:', md5);

// HMAC
const hmac = crypto.createHmac('sha256', 'secret-key')
  .update('message')
  .digest('hex');
console.log('HMAC:', hmac);

// 랜덤 UUID
console.log('UUID:', crypto.randomUUID());

// 랜덤 바이트
const randomBytes = crypto.randomBytes(16);
console.log('Random:', randomBytes.toString('hex'));

// AES 암호화
const key = 'my-secret-key-32-bytes-long!!!!';
const cipher = crypto.createCipher('aes-256-cbc', key);
let encrypted = cipher.update('비밀 메시지', 'utf8', 'hex');
encrypted += cipher.final('hex');
console.log('암호화:', encrypted);

// AES 복호화
const decipher = crypto.createDecipher('aes-256-cbc', key);
let decrypted = decipher.update(encrypted, 'hex', 'utf8');
decrypted += decipher.final('utf8');
console.log('복호화:', decrypted);
```

---

## PM2와 함께 실행

### wrapper 스크립트
```bash
#!/bin/bash
# run-app.sh
exec /home/kim/bin/kim-node /home/kim/app/server.js
```

### PM2 설정
```bash
# 실행
pm2 start run-app.sh --name my-kim-app

# 상태 확인
pm2 status

# 로그 보기
pm2 logs my-kim-app

# 재시작
pm2 restart my-kim-app

# 중지
pm2 stop my-kim-app
```

---

## 메모리 사용량 비교

| 서비스 | Node.js | kim-node | 절감 |
|--------|---------|----------|------|
| HTTP 서버 | 90MB | 4MB | 95% |
| REST API | 100MB | 5MB | 95% |
| SQLite API | 120MB | 6MB | 95% |

kim-node는 Node.js 대비 **약 20배** 적은 메모리를 사용합니다.
