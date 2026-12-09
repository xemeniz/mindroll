#!/usr/bin/env python3
"""STATION · pone la skin STATION en el ui/index.html de un plugin (idempotente) y genera su fondo.
Uso (desde la raíz del repo):  python3 common/station/apply.py PLUGIN ALTO_VENTANA
PLUGIN = rise | key | roll | verse | breath. ALTO_VENTANA = alto total del editor a tamaño normal (web + barra nativa).
Los archivos comunes viven en common/station/ y son los mismos en todos los plugins STATION."""
import json, pathlib, re, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent

CFG = {
    'rise':   dict(name='RISE',   prefix='mr', acc='#ff8a6b', acc2='#ffb39e', acc3='#c9512f', react='rise',
                   blobs=[['calc(100% - 330px)', '-210px', '560px', '420px'], ['-260px', 'calc(100% - 260px)', '520px', '420px'], ['38%', 'calc(100% - 120px)', '360px', '260px']]),
    'key':    dict(name='KEY',    prefix='mk', acc='#c6f06b', acc2='#ddf7a6', acc3='#5e8a14', react='key',
                   blobs=[['-250px', '-220px', '540px', '420px'], ['calc(100% - 300px)', 'calc(100% - 280px)', '540px', '440px'], ['55%', '-170px', '340px', '260px']]),
    'roll':   dict(name='ROLL',   prefix='mo', acc='#c9b5ff', acc2='#ddd0ff', acc3='#6a4fc9', react='roll',
                   blobs=[['calc(100% - 310px)', 'calc(100% - 300px)', '560px', '440px'], ['-280px', '-230px', '520px', '420px'], ['46%', '-180px', '340px', '260px']]),
    'verse':  dict(name='VERSE',  prefix='mv', acc='#7ee3f0', acc2='#b4eff6', acc3='#1f8a99', react='verse',
                   blobs=[['calc(100% - 320px)', '-220px', '560px', '420px'], ['calc(100% - 340px)', 'calc(100% - 260px)', '560px', '420px']]),
    'breath': dict(name='BREATH', prefix='br', acc='#ffd25e', acc2='#ffe39b', acc3='#a8780c', react='breath',
                   blobs=[['-260px', 'calc(100% - 270px)', '540px', '440px'], ['calc(100% - 300px)', '-220px', '520px', '420px']]),
}

def main():
    plugin, height = sys.argv[1], int(sys.argv[2])
    c = CFG[plugin]
    ui = ROOT / 'ui' / 'index.html'
    html = ui.read_text()

    # quita una versión anterior de la skin
    html = re.sub(r'\n?<style id="station-fonts">.*?</style>', '', html, flags=re.S)
    html = re.sub(r'\n?<style id="station-skin">.*?</style>', '', html, flags=re.S)
    html = re.sub(r'\n?<script id="station-js">.*?</script>', '', html, flags=re.S)

    css = (HERE / 'station.css').read_text()
    for k in ('acc', 'acc2', 'acc3'):
        css = css.replace('@@%s@@' % k.upper(), c[k])
    assert '@@' not in css
    cfg = json.dumps(dict(prefix=c['prefix'], react=c['react'], blobs=c['blobs']))
    block = ('\n<style id="station-fonts">\n' + (HERE / 'station-fonts.css').read_text() + '</style>'
             '\n<style id="station-skin">\n' + css + '</style>'
             '\n<script id="station-js">\nwindow.STATION_CFG=' + cfg + ';\n' + (HERE / 'station.js').read_text() + '</script>\n')
    i = html.index('</head>')
    html = html[:i].rstrip('\n') + block + html[i:]

    # nombre en la interfaz y serie
    html = re.sub(r'(<div class="logo">(?:<img[^>]*>)?<b>)MIND ?[A-Z]+(</b>)', r'\g<1>%s\2' % c['name'], html)
    html = html.replace('<span>Series</span> Mind Series', '<span>Series</span> STATION')
    # el plugin ya no es de MIND SERIES: fuera el MIND de los textos que se ven
    html = re.sub(r'\bMIND ?(RISE|KEY|ROLL|VERSE|BREATH)\b', c['name'], html)
    html = re.sub(r'<title>.*?</title>', '<title>%s &#183; STATION &#183; Dj Nan&#233;</title>' % c['name'], html, count=1)
    ui.write_text(html)

    # fondo (lo usan la web y el editor nativo)
    subprocess.run([sys.executable, str(HERE / 'make_bg.py'), plugin, str(height), str(ROOT / 'ui')], check=True)
    print('STATION', c['name'], '->', ui, len(html) // 1024, 'KB')

if __name__ == '__main__':
    main()
