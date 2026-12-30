// Runs the project's own Python converter (assets/restool.py) in the browser, once for each device.
const FROM = 'https://cdn.jsdelivr.net/pyodide/v314.0.8/full/';
onmessage = async ({ data }) => {
  try {
    postMessage({ step: 'Fetching the converter' });
    const { loadPyodide } = await import(FROM + 'pyodide.mjs');
    const py = await loadPyodide({ indexURL: FROM, stdout: () => {}, stderr: () => {} });
    await py.loadPackage(['pillow', 'pyyaml'], { messageCallback: () => {} });
    postMessage({ step: 'Reading your game' });
    const list = await (await fetch(new URL('assets/list.json', import.meta.url))).json();
    py.FS.mkdirTree('/game/assets/sprites'); py.FS.mkdirTree('/game/other');
    await Promise.all([...list.map((n) => 'assets/' + n), 'other/3x5_font.png'].map(async (n) => py.FS.writeFile('/game/' + n, new Uint8Array(await (await fetch(new URL(n, import.meta.url))).arrayBuffer()))));
    py.FS.writeFile('/game/zelda3.sfc', data);
    postMessage({ step: 'Building the world' });
    py.runPython("import sys, runpy\nsys.path.insert(0, '/game/assets')\nsys.argv = ['/game/assets/restool.py', '--extract-from-rom', '-r', '/game/zelda3.sfc']\nrunpy.run_path('/game/assets/restool.py', run_name='__main__')");
    const done = py.FS.readFile('/game/zelda3_assets.dat');
    postMessage({ done }, [done.buffer]);
  } catch (e) { console.error(e); postMessage({ wrong: 'The game file could not be converted. ' + String(e.message || e).trim().split('\n').pop() }); }
};
