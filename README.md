# kim-node

> **Node.js 대체 - 초경량 JavaScript 런타임** | 1.3MB | 5ms 시작

Kim Stack 3종세트의 런타임 컴포넌트

## 🎯 특징

| 기능 | 설명 |
|------|------|
| **QuickJS 엔진** | ES2023 지원, Fabrice Bellard 개발 |
| **완전 내장** | 모든 소스 포함, npm 불필요 |
| **초경량** | 1.3MB 바이너리, 5MB 메모리 |
| **빠른 시작** | 5ms (Node.js: 30ms) |
| **epoll 기반** | 고성능 비동기 I/O |
| **SQLite3 내장** | 데이터베이스 기본 포함 |

## 📊 성능

| 항목 | kim-node | Node.js | 비교 |
|------|----------|---------|------|
| 바이너리 | 1.3MB | 100MB+ | 77x 작음 |
| 시작 시간 | 5ms | 30ms | 6x 빠름 |
| 메모리 | 5MB | 30MB+ | 6x 적음 |

## 🔧 빌드

```bash
sudo apt-get install -y cmake pkg-config libsqlite3-dev zlib1g-dev
mkdir build && cd build
cmake .. && make -j$(nproc)
```

## 🚀 사용법

```bash
knode script.js          # 스크립트 실행
knode -e "code"          # 인라인 실행
knode                    # REPL
```

## 📦 지원 모듈

- fs, http, path, os, sqlite

## 🔄 Kim Stack 3종세트

| 프로젝트 | 대체 대상 | 크기 | 경량화 |
|----------|-----------|------|--------|
| kim-nginx | Nginx | 102KB | 10x |
| **kim-node** | Node.js | 1.3MB | 77x |
| KPM | PM2 | 15KB | 3,333x |

---

**Created by Kim** | **2025-12-30**
