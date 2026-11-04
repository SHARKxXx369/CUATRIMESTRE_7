import sys, json
from playwright.sync_api import sync_playwright
mock = open('mock.js').read()
errs = []
with sync_playwright() as p:
    b = p.chromium.launch()
    for name, vp in (('desk', {'width':1320,'height':900}), ('mob', {'width':390,'height':844})):
        pg = b.new_page(viewport=vp, device_scale_factor=1 if name=='desk' else 2)
        pg.on('console', lambda m: errs.append(('console', m.type, m.text)) if m.type in ('error','warning') else None)
        pg.on('pageerror', lambda e: errs.append(('pageerror', str(e))))
        pg.add_init_script(mock)
        pg.goto('file:///home/claude/bench/pagina.html')
        pg.wait_for_timeout(800)
        # armar y subir throttle
        pg.click('#btnArm'); pg.wait_for_timeout(300)
        pg.evaluate("document.getElementById('thr').value=35; document.getElementById('thr').dispatchEvent(new Event('input'))")
        pg.click('#btnRec'); pg.wait_for_timeout(5500)
        pg.screenshot(path=f'/home/claude/bench/{name}_panel.png', full_page=True)
        if name == 'desk':
            # estados
            print('chips:', pg.inner_text('.chips').replace('\n',' | '))
            print('thr real:', pg.inner_text('#thrReal'), 'cmd slider:', pg.input_value('#thr'))
            # paro con teclado
            pg.keyboard.press('Space'); pg.wait_for_timeout(500)
            print('tras Espacio -> armado chip:', pg.inner_text('#chArm'), '| slider:', pg.input_value('#thr'))
            # barrido
            pg.click('#btnArm'); pg.wait_for_timeout(300)
            pg.click('.tab-b[data-t=barrido]')
            pg.fill('#swFrom','10'); pg.fill('#swTo','40'); pg.fill('#swStep','10'); pg.fill('#swDwell','4')
            pg.fill('#mMotor','2207 1900KV'); pg.fill('#mProp','5045')
            pg.click('#btnSw'); pg.wait_for_timeout(9000)
            pg.screenshot(path='/home/claude/bench/desk_sw_mid.png', full_page=True)
            pg.wait_for_timeout(9500)
            print('filas tabla:', pg.locator('#tbody tr').count(), '| texto:', pg.inner_text('#swTxt'))
            pg.select_option('#xyY','6'); pg.select_option('#xyX','2')
            pg.wait_for_timeout(300)
            pg.screenshot(path='/home/claude/bench/desk_sw_end.png', full_page=True)
            with pg.expect_download() as dl:
                pg.click('#btnResCsv')
            d = dl.value; print('descarga:', d.suggested_filename)
            print(open(d.path()).read()[:420])
            pg.click('.tab-b[data-t=calib]'); pg.wait_for_timeout(700)
            pg.screenshot(path='/home/claude/bench/desk_calib.png', full_page=True)
            pg.click('.tab-b[data-t=arch]'); pg.wait_for_timeout(700)
            pg.screenshot(path='/home/claude/bench/desk_arch.png', full_page=True)
            # desconexión
            pg.evaluate("window.__mockOffline=true"); pg.wait_for_timeout(1500)
            print('sin conexión -> banner:', pg.is_visible('#banner'), '|', pg.inner_text('#chConn'))
    b.close()
print('ERRORES:', json.dumps(errs, ensure_ascii=False)[:1500])
