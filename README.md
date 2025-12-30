# kim-node v1.0

> 초경량 JavaScript 런타임 - Node.js 대체 (1.3MB)

## 특징

| 항목 | kim-node | Node.js |
|------|----------|---------|
| 바이너리 크기 | **1.3MB** | 90MB |
| 메모리 사용 | ~5MB | ~30MB |
| 시작 시간 | <10ms | ~100ms |
| ES6+ 지원 | ✅ | ✅ |
| npm 호환 | 부분 | ✅ |

## 빌드

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

### 의존성
- C++17 컴파일러
- CMake 3.10+
- QuickJS (내장)

## 사용법

### 스크립트 실행
```bash
./kim-node script.js
```

### REPL 모드
```bash
./kim-node
> console.log("Hello, Kim-Node!")
Hello, Kim-Node!
```

### HTTP 서버 예제
```javascript
// server.js
const http = require(http);

const server = http.createServer((req, res) => {
    res.writeHead(200, {Content-Type: text/plain});
    res.end(Hello from kim-node!);
});

server.listen(3000, () => {
    console.log(Server running on port 3000);
});
```

```bash
./kim-node server.js
```

## 내장 모듈

| 모듈 | 설명 |
|------|------|
| `http` | HTTP 서버/클라이언트 |
| `fs` | 파일 시스템 |
| `path` | 경로 처리 |
| `os` | 시스템 정보 |
| `console` | 콘솔 출력 |
| `process` | 프로세스 정보 |

## 아키텍처

```
┌─────────────────────────────────────┐
│           kim-node                  │
├─────────────────────────────────────┤
│  JavaScript Engine (QuickJS)        │
│  - ES2020 지원                      │
│  - 빠른 파싱/실행                   │
├─────────────────────────────────────┤
│  Native Bindings (C++)              │
│  - HTTP (libuv 기반)                │
│  - File I/O                         │
│  - Process management               │
├─────────────────────────────────────┤
│  Event Loop (libuv)                 │
│  - Non-blocking I/O                 │
│  - Timer/Immediate                  │
└─────────────────────────────────────┘
```

## Kim Stack

kim-node는 Kim Stack의 일부입니다:

| 컴포넌트 | 크기 | 대체 |
|----------|------|------|
| kim-nginx | 122KB | Nginx (1.3MB) |
| **kim-node** | **1.3MB** | Node.js (90MB) |
| KPM | 15KB | PM2 (50MB) |
| **합계** | **1.4MB** | **141MB** |

**107배 경량화** 달성!

## 라이선스

MIT License

## 저자

Kim Stack Project
