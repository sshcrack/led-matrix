import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { cleanup, fireEvent, render, screen, waitFor } from '@testing-library/react'
import PresenceCard, { type PresenceStatus } from './PresenceCard'

const phone = { mac: 'a2:00:00:00:00:01', name: 'Phone one', visible: true, last_seen: 1_700_000_000, since: 1_700_000_000, gaps: [] }
const base: PresenceStatus = {
  enabled: true, control: false, away_minutes: 20, guests_until: null, phones: [phone], nobody_home: false,
  network_ok: true, scanning: false, devices: [], this_device: null,
}
let current: unknown
const posted: [string, unknown][] = []

beforeEach(() => {
  posted.length = 0
  vi.stubGlobal('fetch', vi.fn((url: string, init?: RequestInit) => {
    if (init?.method === 'POST') {
      const patch = JSON.parse(init.body as string) as object
      posted.push([new URL(url, 'http://panel').pathname.replace('/__api', ''), patch])
      const next = { ...(current as PresenceStatus), ...patch }
      // Like the daemon: a phone always comes back with its status.
      current = { ...next, phones: next.phones.map((p) => ({ ...phone, ...p })) }
    }
    return Promise.resolve(new Response(JSON.stringify(current)))
  }))
})
afterEach(() => { cleanup(); vi.unstubAllGlobals() })

describe('home detection', () => {
  it('shows only the switch while it is off', async () => {
    current = { ...base, enabled: false }
    render(<PresenceCard />)
    fireEvent.click(await screen.findByRole('switch', { name: 'Home detection' }))
    await waitFor(() => expect(posted).toEqual([['/presence', { enabled: true }]]))
  })

  it('adds the device that shows the page and keeps the others', async () => {
    current = { ...base, this_device: { mac: 'a2:00:00:00:00:02', ip: '10.0.0.2', name: '' } }
    render(<PresenceCard />)
    fireEvent.click(await screen.findByRole('button', { name: 'Add this device' }))
    await waitFor(() => expect(posted).toEqual([['/presence', {
      phones: [{ mac: phone.mac, name: phone.name }, { mac: 'a2:00:00:00:00:02', name: 'My phone' }],
    }]]))
  })

  it('does not offer a registered phone again', async () => {
    const known = { mac: phone.mac, ip: '10.0.0.1', name: 'phone' }
    current = { ...base, this_device: known, devices: [known] }
    render(<PresenceCard />)
    await screen.findByRole('button', { name: 'Find devices' })
    expect(screen.queryByRole('button', { name: 'Add this device' })).toBeNull()
    expect(screen.queryByRole('list', { name: 'Devices found' })).toBeNull()
  })

  it('lists how long a phone was out of sight', async () => {
    current = { ...base, phones: [{ ...phone, gaps: [{ from: 1_700_000_000, to: 1_700_004_500 }] }] }
    render(<PresenceCard />)
    expect(await screen.findByText(/1 h 15 min/)).toBeTruthy()
  })

  it('keeps the waiting time within its limits and can welcome guests', async () => {
    current = { ...base, control: true }
    render(<PresenceCard />)
    fireEvent.blur(await screen.findByLabelText('Minutes until it goes off'), { target: { value: '1' } })
    await waitFor(() => expect(posted).toEqual([['/presence', { away_minutes: 5 }]]))
    const guests = screen.getByRole('button', { name: 'Guests: keep it on for 24 hours' }) as HTMLButtonElement
    await waitFor(() => expect(guests.disabled).toBe(false))
    fireEvent.click(guests)
    await waitFor(() => expect(posted).toHaveLength(2))
    expect(posted[1]).toEqual(['/presence', { guest_hours: 24 }])
  })

  it('is hidden with an older daemon', async () => {
    current = { error: 'Not found' }
    const { container } = render(<PresenceCard />)
    await waitFor(() => expect(fetch).toHaveBeenCalled())
    expect(container.textContent).toBe('')
  })
})
