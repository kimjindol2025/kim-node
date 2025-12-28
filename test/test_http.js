// http 모듈 테스트
const http = require('http');

console.log('=== http 모듈 테스트 ===');

// HTTP 서버 생성
const server = http.createServer((req, res) => {
    console.log(`${req.method} ${req.url}`);
    
    res.writeHead(200, {'Content-Type': 'text/plain'});
    res.end('Hello from kim-node HTTP server!');
});

server.listen(9877, () => {
    console.log('HTTP 서버 시작: http://localhost:9877');
});

// 5초 후 종료
setTimeout(() => {
    console.log('서버 종료');
    server.close();
}, 5000);
