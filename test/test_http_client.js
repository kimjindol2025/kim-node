// http.get 테스트 (로컬 9877)
const http = require('http');

console.log('=== http.get 테스트 ===');

// 로컬 서버에 요청
http.get('http://localhost:9877/', (res) => {
    console.log('상태코드:', res.statusCode);
    
    res.on('data', (chunk) => {
        console.log('응답:', chunk);
    });
    
    res.on('end', () => {
        console.log('응답 완료');
    });
});

console.log('요청 전송됨');
