# KimNode

JavaScript 런타임 (Node.js 대체)

## 특징

- **V8 JavaScript Engine**: Google V8 기반
- **Event-driven I/O**: libuv 이벤트 루프
- **HTTP 모듈**: http.createServer() 지원
- **파일 시스템**: fs.readFile, fs.writeFile
- **console API**: console.log, console.error
- **모듈 시스템**: require() (CommonJS)

## 빌드

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install
```

## 사용법

```bash
# JavaScript 파일 실행
kimnode server.js

# REPL 모드
kimnode
```

## 예제: HTTP 서버

```javascript
// server.js
const http = require('http');

const server = http.createServer((req, res) => {
  console.log(`${req.method} ${req.url}`);

  res.writeHead(200, {'Content-Type': 'text/plain'});
  res.end('Hello from KimNode!\n');
});

server.listen(3000, () => {
  console.log('Server running on port 3000');
});
```

```bash
# 실행
kimnode server.js

# 테스트
curl http://localhost:3000/
```

## API 지원 현황

### Global
- [x] console.log
- [ ] setTimeout
- [ ] setInterval

### Modules
- [ ] http
  - [ ] http.createServer()
  - [ ] request
  - [ ] response
- [ ] fs
  - [ ] fs.readFile()
  - [ ] fs.writeFile()
- [ ] path
- [ ] os

## 성능 목표

- JavaScript 실행: Node.js 대비 90%+
- 메모리 사용: < 50MB (idle)
- HTTP RPS: 5,000+ (단일 스레드)

## 개발 상태

- [ ] V8 임베딩
- [ ] console.log
- [ ] JavaScript 파일 실행
- [ ] http 모듈
- [ ] fs 모듈

## 라이선스

MIT License
