console.log('os 모듈 테스트');
const os = require('os');
console.log('hostname:', os.hostname());
console.log('platform:', os.platform());
console.log('arch:', os.arch());
console.log('homedir:', os.homedir());
console.log('완료');
