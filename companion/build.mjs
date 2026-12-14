import { build } from 'esbuild'
import { copyFile, mkdir, readFile } from 'node:fs/promises'

await mkdir('dist', {recursive:true})
await copyFile('index.html','dist/index.html')
const licences = await Promise.all(['react','react-dom','scheduler'].map(name =>
  readFile('node_modules/'+name+'/LICENSE','utf8')))
await build({
  entryPoints:['app.jsx'], bundle:true, minify:true, outfile:'dist/app.js',
  target:['safari14','chrome90'], legalComments:'inline',
  banner:{js:'/*! React, React DOM and Scheduler\n'+[...new Set(licences)].join('\n')+'*/'}
})
await copyFile('app.css','dist/app.css')
