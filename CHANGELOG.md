# kim-node Changelog

## v0.2.1 (2025-12-30)

### 버그 수정
- **HTTP 서버 이벤트 루프 버그 수정**
  - `hasActiveHttpServers()` 함수 추가
  - `EventLoop::hasWork()`에서 HTTP 서버 활성 상태 체크
  - 서버가 listen 후 이벤트 루프 즉시 종료되던 문제 해결

## v0.2.0 (2025-12-29)

### 기능
- 기본 모듈 구현
  - console, fs, path, os
  - http, net, buffer, events
  - crypto, child_process, url
  - querystring, util, assert
  - stream, zlib, dns
- QuickJS 엔진 통합
- epoll 기반 이벤트 루프
- HTTP 서버/클라이언트

## v0.1.0 (2025-12-28)

### 초기 릴리스
- QuickJS 엔진 기반 JavaScript 런타임
- 기본 console.log 지원
