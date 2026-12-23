import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { cleanup, fireEvent, render, screen, waitFor } from '@testing-library/react'
import HaloCard, { type HaloSettings } from './HaloCard'

const settings: HaloSettings = {
  enabled: true, mode: 'match', brightness: 50, boost: 50, protocol: 2, color: '#ffb070', led_count: 40,
  device: '/dev/serial0', rotation: 0, reverse: true, first_led: 0, scene_lights: true,
}
let current: HaloSettings
const posted: unknown[] = []

beforeEach(() => {
  posted.length = 0
  vi.stubGlobal('fetch', vi.fn((_url: string, init?: RequestInit) => {
    if (init?.method === 'POST') {
      const patch = JSON.parse(init.body as string) as Partial<HaloSettings>
      posted.push(patch)
      current = { ...current, ...patch }
    }
    return Promise.resolve(new Response(JSON.stringify({ settings: current, error: null, device_open: true, frames_sent: 1 })))
  }))
})
afterEach(() => { cleanup(); vi.unstubAllGlobals() })

describe('halo scene lights', () => {
  it('switches the scene lights off and on', async () => {
    current = settings
    render(<HaloCard />)
    const toggle = await screen.findByRole('switch', { name: 'Scene light effects' })
    expect(toggle.getAttribute('aria-checked')).toBe('true')
    fireEvent.click(toggle)
    await waitFor(() => expect(toggle.getAttribute('aria-checked')).toBe('false'))
    expect(posted).toEqual([{ scene_lights: false }])
  })

  it.each([
    ['a fixed colour', { mode: 'fixed' as const }],
    ['an older daemon', { scene_lights: undefined }],
  ])('is hidden with %s', async (_name, change) => {
    current = { ...settings, ...change }
    render(<HaloCard />)
    await screen.findByRole('switch', { name: 'Rear halo light' })
    expect(screen.queryByRole('switch', { name: 'Scene light effects' })).toBeNull()
  })
})
