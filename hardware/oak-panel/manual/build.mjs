import { guide, nav } from './guide.mjs'
import { build } from 'esbuild'
import { readFileSync as read, writeFileSync } from 'node:fs'
const root = '../exports/v08/'
const {
  outputFiles: [js],
} = await build({
  entryPoints: ['viewer.js'],
  bundle: true,
  write: false,
  minify: true,
  legalComments: 'inline',
})
const model = read(root + 'assembly-v08.glb').toString('base64')
const page = read('index.html', 'utf8')
  .replace('NAV_DATA', () => nav)
  .replace('BOOK_DATA', () => guide)
  .replace('BOOK_CSS', () => read('book.css', 'utf8'))
  .replace('MODEL_DATA', () => model)
  .replace('SCRIPT_DATA', () => js.text.replaceAll('</script', '<\\/script'))
  .replace('THREE_LICENSE', () => read('node_modules/three/LICENSE', 'utf8'))
writeFileSync(root + 'v08-workshop.html', page)
