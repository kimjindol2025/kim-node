// net 모듈 테스트
const net = require('net');

console.log('=== net 모듈 테스트 ===');

// TCP 서버 생성
const server = net.createServer((socket) => {
    console.log('클라이언트 연결됨');
    
    socket.on('data', (data) => {
        console.log('수신:', data);
        socket.write('Echo: ' + data);
    });
    
    socket.on('close', () => {
        console.log('클라이언트 연결 종료');
    });
});

server.listen(9876, () => {
    console.log('서버 시작: 포트 9876');
});

// 3초 후 종료
setTimeout(() => {
    console.log('서버 종료');
    server.close();
}, 3000);
