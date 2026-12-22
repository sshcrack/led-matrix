import { useRef, useState } from 'react'
import { ChevronDown } from 'lucide-react'
import { Button } from '~/components/ui/button'
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from '~/components/ui/collapsible'
import { Input } from '~/components/ui/input'
import { Label } from '~/components/ui/label'
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '~/components/ui/select'
import { cn } from '~/lib/utils'
import { initialHaloAlignment, maxLeds, wrap, type HaloAlignmentLayout, type HaloTestStep } from './useHaloAlignment'
import type { HaloSettings } from './HaloCard'

export type HaloSetupSettings = Pick<HaloSettings,
  'led_count' | 'reverse' | 'first_led' | 'sample_columns' | 'sample_depth' | 'protocol'>

const steps: { id: HaloTestStep, title: string, hint: string }[] = [
  { id: 'count', title: 'LED count', hint: 'Every LED glows white and the last one is orange. No orange: lower the count. Dark LEDs after the orange one: raise it.' },
  { id: 'start', title: 'First LED', hint: 'One LED is lit. Select the dot where you see it.' },
  { id: 'direction', title: 'Direction', hint: 'A light runs around the strip. Which way does it go?' },
  { id: 'sides', title: 'Check', hint: 'Each side has its own colour, as drawn here. If the colours change before or after a corner, shift them with − and +.' },
]

// Clockwise from the top, the same colours as Halo::kSideColors in the daemon.
const sides = [
  { name: 'top', className: 'inset-x-0 top-0 h-1.5 bg-red-500' },
  { name: 'right', className: 'inset-y-0 right-0 w-1.5 bg-green-500' },
  { name: 'bottom', className: 'inset-x-0 bottom-0 h-1.5 bg-blue-500' },
  { name: 'left', className: 'inset-y-0 left-0 w-1.5 bg-amber-400' },
]

const isIntegerIn = (value: number, min: number, max: number) => Number.isInteger(value) && value >= min && value <= max

// Slots run clockwise from the top-left corner of the display, as seen from the front.
function onFrame(index: number, count: number): [number, number] {
  const at = 4 * index / count
  if (at < 1) return [at, 0]
  if (at < 2) return [1, at - 1]
  if (at < 3) return [3 - at, 1]
  return [0, 4 - at]
}

export function HaloSetup({ settings, saving, testStatus, onAlignmentChange, onSave }: {
  settings: HaloSettings
  saving: boolean
  testStatus: 'starting' | 'active' | 'unavailable' | null
  onAlignmentChange: (layout: HaloAlignmentLayout) => void
  onSave: (layout: HaloSetupSettings) => void
}) {
  const [initial] = useState(() => initialHaloAlignment(settings))
  const [step, setStep] = useState(0)
  const [layoutCount, setLayoutCount] = useState(initial.led_count)
  const [position, setPosition] = useState(initial.first_led)
  // The older rotation settings stay in use until the position was set or checked here.
  const [positionSet, setPositionSet] = useState(settings.first_led !== undefined && settings.first_led >= 0)
  const dotButtons = useRef<(HTMLButtonElement | null)[]>([])
  const supportsSampling = settings.sample_columns !== undefined && settings.sample_depth !== undefined
  const [columns, setColumns] = useState(String(settings.sample_columns ?? 8))
  const [depth, setDepth] = useState(String(settings.sample_depth ?? 6))
  const [count, setCount] = useState(String(settings.led_count))
  const [protocol, setProtocol] = useState(settings.protocol)
  const [reverse, setReverse] = useState(settings.reverse)
  const ledCount = Number(count)
  const sampleColumns = Number(columns)
  const sampleDepth = Number(depth)
  const validCount = isIntegerIn(ledCount, 1, maxLeds)
  const validSampling = !supportsSampling || (isIntegerIn(sampleColumns, 1, 16) && isIntegerIn(sampleDepth, 3, 24))
  const valid = validCount && validSampling
  const { id, hint } = steps[step]

  const preview = (change: Partial<HaloAlignmentLayout>) => onAlignmentChange({
    led_count: layoutCount, first_led: position, reverse, step: id, ...(protocol !== undefined ? { protocol } : {}), ...change,
  })
  const goTo = (index: number) => {
    setStep(index)
    if (steps[index].id === 'sides') setPositionSet(true)
    preview({ step: steps[index].id })
  }
  const selectSlot = (slot: number, focus = false) => {
    const index = wrap(slot, layoutCount)
    setPosition(index)
    setPositionSet(true)
    preview({ first_led: index })
    if (focus) dotButtons.current[index]?.focus()
  }
  const updateCount = (value: string) => {
    setCount(value)
    const nextCount = Number(value)
    if (!isIntegerIn(nextCount, 1, maxLeds) || nextCount === layoutCount) return
    const nextPosition = wrap(Math.round(position * nextCount / layoutCount), nextCount)
    setPosition(nextPosition)
    setLayoutCount(nextCount)
    preview({ led_count: nextCount, first_led: nextPosition })
  }
  const updateDirection = (next: boolean) => {
    setReverse(next)
    setPositionSet(true)
    preview({ reverse: next })
  }

  return (
    <form className="space-y-5" onSubmit={e => {
      e.preventDefault()
      if (!valid || saving) return
      onSave({
        led_count: ledCount,
        reverse,
        ...(positionSet ? { first_led: position } : {}),
        ...(protocol !== undefined ? { protocol } : {}),
        ...(supportsSampling ? { sample_columns: sampleColumns, sample_depth: sampleDepth } : {}),
      })
    }}>
      <ol className="grid grid-cols-4 gap-1.5">
        {steps.map(({ id: key, title }, index) => (
          <li key={key}>
            <button type="button" aria-current={index === step ? 'step' : undefined} disabled={!validCount}
              className={cn('min-h-10 w-full border-t-2 pt-1.5 text-left text-xs outline-none focus-visible:ring-2 focus-visible:ring-ring sm:text-sm',
                index === step ? 'border-primary font-medium' : 'border-border text-muted-foreground')}
              onClick={() => goTo(index)}>{index + 1}. {title}</button>
          </li>
        ))}
      </ol>

      <p className="text-sm">{hint}</p>

      {id === 'count' && (
        <div className="space-y-1.5">
          <Label htmlFor="halo-led-count">LED count</Label>
          <Input id="halo-led-count" type="number" inputMode="numeric" required min={1} max={maxLeds} step={1}
            value={count} onChange={e => updateCount(e.target.value)} className="h-10 max-w-40 text-base sm:text-sm" />
          <p className="text-xs text-muted-foreground">Up to 200, or 120 with firmware version 1.</p>
        </div>
      )}

      {id === 'direction' && (
        <div className="grid grid-cols-2 gap-2" role="group" aria-label="Strip direction">
          <Button type="button" variant={reverse ? 'outline' : 'default'} aria-pressed={!reverse} className="min-h-12"
            onClick={() => updateDirection(false)}>↻ Clockwise</Button>
          <Button type="button" variant={reverse ? 'default' : 'outline'} aria-pressed={reverse} className="min-h-12"
            onClick={() => updateDirection(true)}>↺ Counterclockwise</Button>
        </div>
      )}

      {(id === 'start' || id === 'sides') && (
        <div className="mx-auto w-full max-w-64 space-y-4 px-4 pt-3">
          <div className="relative grid aspect-square w-full place-items-center rounded-sm border border-border bg-background"
            role="group" aria-label="First LED position">
            <span className="text-xs text-muted-foreground">Display front</span>
            {id === 'sides' && sides.map(side => (
              <span key={side.name} aria-hidden="true" className={cn('pointer-events-none absolute', side.className)} />
            ))}
            {id === 'start' && Array.from({ length: layoutCount }, (_, index) => {
              const [x, y] = onFrame(index, layoutCount)
              const selected = index === position
              const size = Math.min(14, 275 / layoutCount) + '%'
              return (
                <button key={index} type="button" ref={el => { dotButtons.current[index] = el }}
                  aria-label={`LED position ${index + 1} of ${layoutCount}`} aria-pressed={selected}
                  tabIndex={selected ? 0 : -1}
                  style={{ left: x * 100 + '%', top: y * 100 + '%', width: size, height: size }}
                  className="absolute flex -translate-x-1/2 -translate-y-1/2 items-center justify-center rounded-full outline-none focus-visible:ring-2 focus-visible:ring-ring"
                  onClick={() => selectSlot(index)}
                  onKeyDown={e => {
                    if (!['ArrowRight', 'ArrowDown', 'ArrowLeft', 'ArrowUp'].includes(e.key)) return
                    e.preventDefault()
                    selectSlot(index + (e.key === 'ArrowRight' || e.key === 'ArrowDown' ? 1 : -1), true)
                  }}>
                  <span className={cn('shrink-0 rounded-full', selected ? 'size-3 bg-primary ring-4 ring-primary/30' : 'size-1 bg-muted-foreground/55')} />
                </button>
              )
            })}
          </div>
          <div className="flex items-center justify-center gap-2">
            <Button type="button" variant="outline" className="h-10 w-10 px-0" aria-label="Previous LED position"
              onClick={() => selectSlot(position - 1)}>−</Button>
            <span className="min-w-14 text-center text-sm tabular-nums" aria-live="polite">{position + 1} / {layoutCount}</span>
            <Button type="button" variant="outline" className="h-10 w-10 px-0" aria-label="Next LED position"
              onClick={() => selectSlot(position + 1)}>+</Button>
          </div>
        </div>
      )}

      {testStatus !== 'active' && (
        <p className="text-sm text-muted-foreground" aria-live="polite">
          {testStatus === null ? 'Update the matrix to see these steps on the strip.'
            : testStatus === 'unavailable' ? 'The strip is not responding to the setup. Reconnecting…'
              : 'Starting the strip…'}
        </p>
      )}

      {(protocol !== undefined || supportsSampling) && (
        <Collapsible className="border-t border-border pt-2">
          <CollapsibleTrigger className="group flex min-h-10 w-full items-center justify-between text-sm font-medium">
            Advanced
            <ChevronDown className="h-4 w-4 transition-transform group-data-[state=open]:rotate-180" />
          </CollapsibleTrigger>
          <CollapsibleContent className="space-y-4 pt-2">
            {protocol !== undefined && (
              <div className="space-y-1.5">
                <Label htmlFor="halo-protocol">Halo firmware</Label>
                <Select value={String(protocol)} onValueChange={value => { setProtocol(Number(value)); preview({ protocol: Number(value) }) }}>
                  <SelectTrigger id="halo-protocol" className="h-10 text-base sm:text-sm"><SelectValue /></SelectTrigger>
                  <SelectContent>
                    <SelectItem value="1">Version 1 (16 colours)</SelectItem>
                    <SelectItem value="2">Version 2 (one colour per LED)</SelectItem>
                  </SelectContent>
                </Select>
                <p className="text-xs text-muted-foreground">If the strip goes dark with version 2, its firmware is older: go back to version 1.</p>
              </div>
            )}
            {supportsSampling && (
              <fieldset className="grid gap-4 sm:grid-cols-2">
                <legend className="mb-2 text-sm text-muted-foreground">Display sampling, used in Follow the display mode.</legend>
                <div className="space-y-1.5">
                  <Label htmlFor="halo-sample-columns">Samples per row</Label>
                  <Input id="halo-sample-columns" type="number" inputMode="numeric" min={1} max={16} step={1}
                    value={columns} onChange={e => setColumns(e.target.value)} className="h-10 text-base sm:text-sm" />
                  <p className="text-xs text-muted-foreground">1 to 16, in two rows per zone.</p>
                </div>
                <div className="space-y-1.5">
                  <Label htmlFor="halo-sample-depth">Inner row depth (pixels)</Label>
                  <Input id="halo-sample-depth" type="number" inputMode="numeric" min={3} max={24} step={1}
                    value={depth} onChange={e => setDepth(e.target.value)} className="h-10 text-base sm:text-sm" />
                  <p className="text-xs text-muted-foreground">3 to 24 from the edge. The outer row stays at 2 pixels.</p>
                </div>
              </fieldset>
            )}
          </CollapsibleContent>
        </Collapsible>
      )}

      {!validSampling && <p className="text-sm text-destructive">Check the display sampling values under Advanced.</p>}
      <div className="flex justify-between gap-2">
        <Button type="button" variant="outline" className="min-h-10" disabled={step === 0} onClick={() => goTo(step - 1)}>Back</Button>
        <div className="flex gap-2">
          <Button type="submit" variant={step === steps.length - 1 ? 'default' : 'outline'} disabled={saving || !valid} className="min-h-10">Save</Button>
          {step < steps.length - 1 && (
            <Button type="button" className="min-h-10" disabled={!validCount} onClick={() => goTo(step + 1)}>Next</Button>
          )}
        </div>
      </div>
    </form>
  )
}
