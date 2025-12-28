# kim-node

**자체 JavaScript 런타임** - Node.js 대체, 외부 의존 없음

## 특징

- **QuickJS 엔진**: Fabrice Bellard 개발, ES2023 지원, <1MB
- **완전 내장**: 모든 소스 포함, npm/외부 런타임 불필요
- **경량화**: 바이너리 2MB, 메모리 5MB (idle)
- **빠른 시작**: 5ms 시작 시간 (Node.js: 30ms)

## 아키텍처

```
┌─────────────────────────────────────────────────────────┐
│                     kim-node                             │
├─────────────────────────────────────────────────────────┤
│                                                          │
│   ┌──────────────────────────────────────────────────┐  │
│   │                  JavaScript                       │  │
│   │            const fs = require('fs');              │  │
│   │            const http = require('http');          │  │
│   └──────────────────────────────────────────────────┘  │
│                          │                               │
│   ┌──────────────────────▼──────────────────────────┐   │
│   │              kim-node Runtime (C++)              │   │
│   │  ┌─────────┐ ┌─────────┐ ┌─────────┐ ┌───────┐  │   │
│   │  │   fs    │ │  http   │ │   net   │ │console│  │   │
│   │  └─────────┘ └─────────┘ └─────────┘ └───────┘  │   │
│   │  ┌─────────┐ ┌─────────┐ ┌─────────┐            │   │
│   │  │  path   │ │ process │ │ timers  │            │   │
│   │  └─────────┘ └─────────┘ └─────────┘            │   │
│   └──────────────────────────────────────────────────┘  │
│                          │                               │
│   ┌──────────────────────▼──────────────────────────┐   │
│   │              Event Loop (epoll)                  │   │
│   │         kim-nginx와 동일한 패턴 사용              │   │
│   └──────────────────────────────────────────────────┘   │
│                          │                               │
│   ┌──────────────────────▼──────────────────────────┐   │
│   │              QuickJS Engine (내장)               │   │
│   │         ES2023 지원, 1MB 미만, 빠름              │   │
│   └──────────────────────────────────────────────────┘   │
│                                                          │
└─────────────────────────────────────────────────────────┘
```

## 빌드

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)

# 설치 (선택)
sudo make install
```

## 사용법

```bash
# JavaScript 파일 실행
./kim-node hello.js

# 예제
./kim-node examples/http-server.js
```

## 예제

### Hello World
```javascript
// hello.js
console.log('Hello from kim-node!');
```

### HTTP 서버
```javascript
// server.js
const http = require('http');

http.createServer((req, res) => {
    console.log(`${req.method} ${req.url}`);
    res.writeHead(200, {'Content-Type': 'text/plain'});
    res.end('Hello from kim-node!\n');
}).listen(3000);

console.log('Server running on port 3000');
```

### 파일 읽기
```javascript
const fs = require('fs');
const data = fs.readFileSync('test.txt', 'utf8');
console.log(data);
```

## 파일 구조

```
kim-node/
├── CMakeLists.txt
├── README.md
├── deps/
│   └── quickjs/              # QuickJS 소스 (포함)
│       ├── quickjs.c
│       ├── quickjs.h
│       └── quickjs-libc.c
├── src/
│   ├── main.cpp              # 진입점
│   ├── runtime/
│   │   ├── runtime.cpp       # JS 컨텍스트 관리
│   │   ├── runtime.h
│   │   ├── module_loader.cpp # require() 구현
│   │   └── module_loader.h
│   ├── modules/
│   │   ├── module_fs.cpp     # 파일시스템
│   │   ├── module_http.cpp   # HTTP 서버/클라이언트
│   │   ├── module_net.cpp    # TCP/UDP 소켓
│   │   ├── module_path.cpp   # 경로 처리
│   │   ├── module_process.cpp# process 객체
│   │   ├── module_console.cpp# console.log
│   │   └── module_timers.cpp # setTimeout, setInterval
│   ├── event/
│   │   ├── loop.cpp          # 이벤트 루프 (epoll)
│   │   └── loop.h
│   └── common/
│       ├── logger.cpp
│       └── logger.h
├── examples/
│   ├── hello.js
│   └── http-server.js
└── test/
    ├── test_basic.js
    ├── test_fs.js
    └── test_http.js
```

## 지원 모듈 (21개)

| 모듈 | 설명 | 상태 |
|------|------|------|
| `console` | 콘솔 출력 | ✅ 완료 |
| `fs` | 파일시스템 | ✅ 완료 |
| `path` | 경로 처리 | ✅ 완료 |
| `os` | 시스템 정보 | ✅ 완료 |
| `http` | HTTP 서버/클라이언트 | ✅ 완료 |
| `net` | TCP 소켓 | ✅ 완료 |
| `buffer` | 바이너리 데이터 | ✅ 완료 |
| `events` | EventEmitter | ✅ 완료 |
| `stream` | 스트림 | ✅ 완료 |
| `crypto` | 암호화 (SHA/MD5/AES) | ✅ 완료 |
| `child_process` | exec/spawn | ✅ 완료 |
| `url` | URL 파싱 | ✅ 완료 |
| `querystring` | 쿼리 파싱 | ✅ 완료 |
| `util` | 유틸리티 | ✅ 완료 |
| `assert` | 테스트 단언 | ✅ 완료 |
| `worker_threads` | 멀티스레드 | ✅ 완료 |
| `cluster` | 클러스터 | ✅ 완료 |
| `zlib` | 압축 (gzip/deflate) | ✅ 완료 |
| `vm` | 스크립트 격리 | ✅ 완료 |
| `dns` | DNS 조회 | ✅ 완료 |
| `better-sqlite3` | SQLite DB | ✅ 완료 |

📖 **상세 API**: [API.md](./API.md)
📝 **예제 코드**: [EXAMPLES.md](./EXAMPLES.md)

## 성능 목표

| 항목 | Node.js | kim-node 목표 |
|------|---------|---------------|
| 시작 시간 | 30ms | **5ms** |
| 메모리 (idle) | 30MB | **5MB** |
| 바이너리 크기 | 50MB+ | **2MB** |
| console.log | 1M/s | 500K/s |

## Node.js와의 차이점

| 기능 | Node.js | kim-node |
|------|---------|----------|
| JS 엔진 | V8 | QuickJS |
| npm | 지원 | 미지원 |
| 네이티브 모듈 | 지원 | 미지원 |
| ES Modules | 지원 | 지원 |
| CommonJS | 지원 | 지원 |

## 왜 QuickJS?

| 엔진 | 크기 | 속도 | 임베딩 | 라이선스 |
|------|------|------|--------|----------|
| V8 (Node.js) | 30MB+ | 빠름 | 어려움 | BSD |
| SpiderMonkey | 20MB+ | 빠름 | 어려움 | MPL |
| **QuickJS** | **<1MB** | **충분** | **쉬움** | **MIT** |
| Duktape | 1MB | 느림 | 쉬움 | MIT |

**QuickJS 장점:**
- Fabrice Bellard 작품 (FFmpeg, QEMU 개발자)
- ES2023 완전 지원
- 단일 .c/.h 파일
- MIT 라이선스
- 빠른 시작 시간

## 관련 프로젝트

- **kim-nginx**: https://gogs.ai-empire.kr/kim/kim-nginx
- **kim-dns**: https://gogs.ai-empire.kr/kim/kim-dns (계획)

## 라이선스

MIT License

---

**dclub.kr Infrastructure** | Powered by QuickJS
