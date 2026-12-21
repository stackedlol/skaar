#!/usr/bin/env node
// Dev server for skaar.lol: serves site/public on localhost with live reload. No dependencies.
//   node site/dev.mjs            http://localhost:5173  (PORT=8080 node site/dev.mjs to change it)
// GPLv2 or later.
import { createServer } from 'node:http';
import { readFile, stat } from 'node:fs/promises';
import { watch } from 'node:fs';
import { extname, join, normalize, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('./public', import.meta.url)).replace(/[\\/]$/, '');
const port = Number(process.env.PORT) || 5173;
const types = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
  '.json': 'application/json',
  '': 'text/plain; charset=utf-8', // `surf`, the install script
  '.ps1': 'text/plain; charset=utf-8', // `surf.ps1`, the Windows one
};
const clients = new Set();
const reloader = "<script>new EventSource('/__reload').onmessage = () => location.reload();</script>";

createServer(async (req, res) => {
  const url = new URL(req.url, 'http://localhost');
  if (url.pathname === '/__reload') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-cache', connection: 'keep-alive' });
    res.write(': connected\n\n');
    clients.add(res);
    req.on('close', () => clients.delete(res));
    return;
  }
  let file = normalize(join(root, decodeURIComponent(url.pathname)));
  if (file !== root && !file.startsWith(root + sep)) {
    res.writeHead(403).end();
    return;
  }
  try {
    if ((await stat(file)).isDirectory()) file = join(file, 'index.html');
    let body = await readFile(file);
    const type = types[extname(file)] ?? 'application/octet-stream';
    if (type.startsWith('text/html')) body = body.toString().replace('</body>', `${reloader}\n</body>`);
    res.writeHead(200, { 'content-type': type, 'cache-control': 'no-store' }).end(body);
  } catch {
    res.writeHead(404, { 'content-type': 'text/plain; charset=utf-8' }).end('not found\n');
  }
}).listen(port, '127.0.0.1', () => console.log(`skaar.lol dev server: http://localhost:${port}`));

let timer;
watch(root, { recursive: true }, () => {
  clearTimeout(timer);
  timer = setTimeout(() => { for (const c of clients) c.write('data: reload\n\n'); }, 80);
});
