// 浏览器交互检查：模拟 ESP32 的应答，验证页面行为，不代替实车测试。
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const { chromium } = require('playwright');

const project = path.resolve(__dirname, '..');
const source = fs.readFileSync(path.join(project, 'include/web_ui.h'), 'utf8');
const html = source.split('R"HTML(')[1].split(')HTML";')[0].replaceAll('__WS_PORT__', '81');
const frames = [];
let currentRoute;
let reply = true;
let busy = false;
let storedSpeed = 160;
async function waitFor(predicate, label) {
  const end = Date.now() + 2500;
  while (Date.now() < end) {
    if (await predicate()) return;
    await new Promise(resolve => setTimeout(resolve, 20));
  }
  throw new Error(`Timed out: ${label}`);
}

(async () => {
  const server = http.createServer((req, res) => {
    res.writeHead(200, {'Content-Type':'text/html; charset=utf-8'});
    res.end(html);
  });
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  let browser;
  try {
    browser = await chromium.launch({headless:true,
      ...(process.env.CAR_BROWSER_CHANNEL ? {channel:process.env.CAR_BROWSER_CHANNEL} : {})});
    const context = await browser.newContext({viewport:{width:390,height:844}, deviceScaleFactor:1, hasTouch:true});
    const page = await context.newPage();
    const errors = [];
    page.on('pageerror', error => errors.push(String(error)));
    await page.routeWebSocket(/ws:\/\//, route => {
      currentRoute = route;
      route.onMessage(text => {
        frames.push(String(text));
        if (!reply) return;
        let direction = 'S';
        if (String(text).startsWith('D ')) {
          const parts = String(text).split(' ');
          direction = parts[1];
          storedSpeed = Number(parts[2]);
        }
        route.send(JSON.stringify({type:'state',speed:storedSpeed,direction}));
      });
      route.send(JSON.stringify(busy ? {type:'busy'} : {type:'ready',speed:storedSpeed,direction:'S'}));
    });
    await page.goto(`http://127.0.0.1:${server.address().port}/`);
    await waitFor(() => page.locator('#status').textContent().then(text => text === '已连接'), 'ready');
    assert.equal(await page.locator('#speed').inputValue(), '160');

    // 实际鼠标按下，移出按钮后松开：验证浏览器的原生指针捕获。
    const up = await page.locator('#up').boundingBox();
    await page.mouse.move(up.x + up.width / 2, up.y + up.height / 2);
    await page.mouse.down();
    await waitFor(() => frames.includes('D F 160'), 'pointer forward');
    await page.mouse.move(3, 3);
    await page.mouse.up();
    await waitFor(() => frames.at(-1) === 'D S 160', 'release outside');

    // 原生多点触摸：第二根手指不能抢方向，抬起第二根也不能结束第一根。
    const right = await page.locator('#right').boundingBox();
    const touch = await context.newCDPSession(page);
    const first = {x:up.x + up.width / 2,y:up.y + up.height / 2,id:1};
    const second = {x:right.x + right.width / 2,y:right.y + right.height / 2,id:2};
    const touchIndex = frames.length;
    await page.evaluate(() => {
      window.testEvents = [];
      ['pointerdown','pointerup','pointercancel','lostpointercapture'].forEach(type =>
        document.addEventListener(type, event => testEvents.push([type,event.pointerId,event.target.id]), true));
    });
    await touch.send('Input.dispatchTouchEvent', {type:'touchStart',touchPoints:[first]});
    await waitFor(() => frames.at(-1) === 'D F 160', 'touch forward');
    await touch.send('Input.dispatchTouchEvent', {type:'touchStart',touchPoints:[first,second]});
    await touch.send('Input.dispatchTouchEvent', {type:'touchEnd',touchPoints:[second]});
    assert(!frames.slice(touchIndex).some(frame => frame.startsWith('D R') || frame.startsWith('D S')),
      JSON.stringify({frames:frames.slice(touchIndex),events:await page.evaluate(() => testEvents)}));
    await touch.send('Input.dispatchTouchEvent', {type:'touchCancel',touchPoints:[]});
    await waitFor(() => frames.at(-1) === 'D S 160', 'touch cancel');

    // 页面转入后台时停止并释放连接，回到前台不会自动行驶。
    await page.evaluate(() => {
      Object.defineProperty(document, 'hidden', {configurable:true,value:true});
      document.dispatchEvent(new Event('visibilitychange'));
    });
    assert(await page.locator('#up').isDisabled());
    await page.evaluate(() => {
      Object.defineProperty(document, 'hidden', {configurable:true,value:false});
      document.dispatchEvent(new Event('visibilitychange'));
    });
    await waitFor(() => page.locator('#up').isEnabled(), 'foreground reconnect');

    // 键盘按住时调速，仍保持同一方向。
    await page.keyboard.down('w');
    await page.locator('#speed').evaluate(slider => {
      slider.value = '210'; slider.dispatchEvent(new Event('input'));
    });
    await waitFor(() => frames.includes('D F 210'), 'speed while moving');
    assert.equal(await page.locator('#motion').textContent(), '前进');
    await page.keyboard.up('w');
    await waitFor(() => frames.at(-1) === 'D S 210', 'keyboard release');

    // 多键按住：松开最后按下的键时回到仍按住的方向。
    await page.keyboard.down('w'); await page.keyboard.down('a');
    await waitFor(() => frames.at(-1) === 'D L 210', 'last direction key');
    await page.keyboard.up('a');
    await waitFor(() => frames.at(-1) === 'D F 210', 'remaining direction key');
    await page.keyboard.press('Space');
    await waitFor(() => frames.at(-1) === 'D S 210', 'space stop');
    await page.keyboard.up('w');

    // 断线重连后，仍按住的旧按键不能恢复运动。
    await page.keyboard.down('w');
    await waitFor(() => frames.at(-1) === 'D F 210', 'drive before disconnect');
    currentRoute.close();
    await waitFor(() => page.locator('#up').isDisabled(), 'disconnect disables controls');
    await page.locator('#reconnect').click();
    await waitFor(() => page.locator('#up').isEnabled(), 'reconnect');
    const reconnectIndex = frames.length;
    await page.keyboard.down('w');
    await new Promise(resolve => setTimeout(resolve, 180));
    assert(!frames.slice(reconnectIndex).some(frame => frame.startsWith('D F')));
    await page.keyboard.up('w');
    await page.keyboard.down('w');
    await waitFor(() => frames.at(-1) === 'D F 210', 'fresh press after reconnect');
    await page.keyboard.up('w');

    // 设备无应答时关闭控制，不能持续发送运动。
    reply = false;
    await page.keyboard.down('w');
    await waitFor(() => page.locator('#up').isDisabled(), 'missing acknowledgement');
    await page.keyboard.up('w');
    reply = true;
    await page.locator('#reconnect').click();
    await waitFor(() => page.locator('#up').isEnabled(), 'recover from silence');

    // 已被别的页面占用时显示原因，并保持控制禁用。
    busy = true;
    await page.locator('#reconnect').click();
    await waitFor(() => page.locator('#status').textContent().then(text => text === '正在被控制'), 'busy');
    assert(await page.locator('#up').isDisabled());
    busy = false;
    await page.locator('#reconnect').click();
    await waitFor(() => page.locator('#up').isEnabled(), 'ready for preview');

    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > innerWidth), false);
    if (process.env.CAR_PREVIEW_PATH) await page.screenshot({path:process.env.CAR_PREVIEW_PATH,fullPage:true});
    await page.setViewportSize({width:740,height:420});
    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > innerWidth), false);
    assert.deepEqual(errors, []);
    console.log('PASS: pointer capture, multi-touch, touch cancellation, background, live speed, keyboard, stop, reconnect, stale keys, missing ACK, busy state, mobile/landscape layout.');
  } finally {
    if (browser) await browser.close();
    await new Promise(resolve => server.close(resolve));
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
