import { afterEach, describe, expect, it, vi } from 'vitest'
import { cleanup, fireEvent, render, screen } from '@testing-library/react'
import { HaloSetup } from './HaloSetup'
import type { HaloSettings } from './HaloCard'

const settings: HaloSettings = {
  enabled: true, mode: 'match', brightness: 100, boost: 50, protocol: 2, color: '#ffb070', led_count: 40,
  device: '/dev/serial0', rotation: 0, reverse: true, first_led: 0, sample_columns: 8, sample_depth: 6,
}
function mount(change: Partial<HaloSettings> = {}) {
  const onAlignmentChange = vi.fn(), onSave = vi.fn()
  render(<HaloSetup settings={{ ...settings, ...change }} saving={false} testStatus="active"
    onAlignmentChange={onAlignmentChange} onSave={onSave} />)
  return { onAlignmentChange, onSave }
}
const click = (name: string | RegExp) => fireEvent.click(screen.getByRole('button', { name }))
afterEach(cleanup)

describe('halo setup guide', () => {
  it('shows each step on the strip and saves the result', () => {
    const { onAlignmentChange, onSave } = mount()
    fireEvent.change(screen.getByLabelText('LED count'), { target: { value: '36' } })
    expect(onAlignmentChange).toHaveBeenLastCalledWith({ led_count: 36, first_led: 0, reverse: true, step: 'count', protocol: 2 })
    click('Next')
    expect(onAlignmentChange).toHaveBeenLastCalledWith(expect.objectContaining({ led_count: 36, step: 'start' }))
    click('LED position 5 of 36')
    expect(onAlignmentChange).toHaveBeenLastCalledWith(expect.objectContaining({ first_led: 4, step: 'start' }))
    click('Next')
    click(/^↻ Clockwise/)
    expect(onAlignmentChange).toHaveBeenLastCalledWith(expect.objectContaining({ reverse: false, first_led: 4, step: 'direction' }))
    click('Next')
    click('Previous LED position')
    expect(onAlignmentChange).toHaveBeenLastCalledWith(expect.objectContaining({ first_led: 3, step: 'sides' }))
    expect(screen.queryByRole('button', { name: 'Next' })).toBeNull()
    click('Save')
    expect(onSave).toHaveBeenCalledWith({ led_count: 36, reverse: false, first_led: 3, protocol: 2, sample_columns: 8, sample_depth: 6 })
  })

  it('keeps the older rotation until the position was set or checked', () => {
    const { onSave } = mount({ first_led: -1 })
    click('Save')
    expect(onSave.mock.lastCall?.[0]).not.toHaveProperty('first_led')
    click('4. Check')
    click('Save')
    expect(onSave.mock.lastCall?.[0]).toHaveProperty('first_led')
  })
})
