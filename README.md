# kim-node

**자체 JavaScript 런타임** - Node.js 대체, 외부 의존 없음

## 특징

- **QuickJS 엔진**: ES2023 지원, <1MB
- **완전 내장**: npm/외부 런타임 불필요
- **경량화**: 바이너리 ~1.3MB, 메모리 5MB (idle)
- **빠른 시작**: 5ms (Node.js: 30ms)

## 지원 모듈

| 카테고리 | 모듈 |
|----------|------|
| 코어 | console, process, buffer, events |
| 파일 | fs, path |
| 네트워크 | http, net, dns |
| 유틸 | url, querystring, util, assert |
| 기타 | crypto, child_process, os, stream, zlib |

## 빌드

```bash
# 의존성 (Ubuntu/Debian)
sudo apt-get install -y cmake pkg-config libsqlite3-dev zlib1g-dev

# 빌드
mkdir build && cd build
cmake ..
make -j$(nproc)

# 설치 (선택)
sudo cp kim-node /usr/local/bin/
```

## 사용법

```bash
# JavaScript 파일 실행
./kim-node hello.js

# REPL
./kim-node
```

## 예제

### Hello World
```javascript
console.log("Hello from kim-node!");
```

### HTTP 서버
```javascript
const http = require("http");

const server = http.createServer((req, res) => {
  res.writeHead(200, {"Content-Type": "application/json"});
  res.end(JSON.stringify({status: "ok", runtime: "kim-node"}));
});

server.listen(3000, () => {
  console.log("Server running on port 3000");
});
```

### 파일 읽기
```javascript
const fs = require("fs");
const content = fs.readFileSync("./data.txt", "utf8");
console.log(content);
```

## 아키텍처

```
┌─────────────────────────────────────────┐
│              kim-node                    │
├─────────────────────────────────────────┤
│         JavaScript (ES2023)              │
├─────────────────────────────────────────┤
│      kim-node Runtime (C++)              │
│  ┌─────┐ ┌─────┐ ┌─────┐ ┌─────┐       │
│  │ fs  │ │http │ │ net │ │ ... │       │
│  └─────┘ └─────┘ └─────┘ └─────┘       │
├─────────────────────────────────────────┤
│        Event Loop (epoll)                │
├─────────────────────────────────────────┤
│        QuickJS Engine                    │
└─────────────────────────────────────────┘
```

## Node.js와 차이점

| 항목 | kim-node | Node.js |
|------|----------|---------|
| 엔진 | QuickJS | V8 |
| 바이너리 크기 | ~1.3MB | ~50MB |
| 시작 시간 | ~5ms | ~30ms |
| npm 지원 | ❌ | ✅ |
| 네이티브 모듈 | ❌ | ✅ |

## 라이선스

MIT

## 링크

- Repository: https://gogs.ai-empire.kr/kim/kim-node
