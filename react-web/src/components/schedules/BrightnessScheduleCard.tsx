import { useState } from 'react'
import { Moon } from 'lucide-react'
import { toast } from 'sonner'
import useFetch from '~/useFetch'
import { useApiUrl } from '~/components/apiUrl/apiUrlContext'
import { Card, CardContent } from '~/components/ui/card'
import { Button } from '~/components/ui/button'
import { Input } from '~/components/ui/input'
import { Label } from '~/components/ui/label'
import { Switch } from '~/components/ui/switch'
import { Skeleton } from '~/components/ui/skeleton'

/** Matches the server's ConfigData::BrightnessSchedule struct */
export interface BrightnessSchedule {
  enabled: boolean
  mode: 'fixed' | 'clock' | 'solar'
  night_warmth: number
  day_brightness: number
  night_brightness: number
  night_start_hour: number
  night_start_minute: number
  night_end_hour: number
  night_end_minute: number
  fade_minutes: number
}

type BrightnessScheduleResponse = BrightnessSchedule & { current_brightness: number; clock_fallback: boolean }

const pad = (n: number) => String(n).padStart(2, '0')
const toTime = (hour: number, minute: number) => `${pad(hour)}:${pad(minute)}`
const fromTime = (value: string): [number, number] => {
  const [h, m] = value.split(':').map((part) => Number.parseInt(part, 10))
  return [Number.isFinite(h) ? h : 0, Number.isFinite(m) ? m : 0]
}
const clamp = (value: number, min: number, max: number) => Math.min(max, Math.max(min, Number.isFinite(value) ? value : min))

function BrightnessScheduleForm({ initial, onSaved }: {
  initial: BrightnessScheduleResponse
  onSaved: (saved: BrightnessScheduleResponse) => void
}) {
  const apiUrl = useApiUrl()
  const [draft, setDraft] = useState<BrightnessSchedule>(initial)
  const [saving, setSaving] = useState(false)
  const update = (patch: Partial<BrightnessSchedule>) => setDraft((prev) => ({ ...prev, ...patch }))

  const save = async (next: BrightnessSchedule) => {
    if (!apiUrl) return
    setSaving(true)
    try {
      const res = await fetch(`${apiUrl}/brightness_schedule`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(next),
      })
      if (!res.ok) throw new Error(`HTTP ${res.status}`)
      const saved = (await res.json()) as BrightnessScheduleResponse
      setDraft(saved)
      onSaved(saved)
      toast.success('Brightness schedule saved')
    } catch {
      setDraft(initial)
      toast.error('Failed to save brightness schedule')
    } finally {
      setSaving(false)
    }
  }

  const dirty = JSON.stringify(draft) !== JSON.stringify(initial)

  const slider = (key: 'day_brightness' | 'night_brightness' | 'night_warmth', label: string) => (
    <div className="space-y-1">
      <Label className="flex items-center justify-between" htmlFor={key}>
        {label}<span className="tabular-nums text-primary">{draft[key]}%</span>
      </Label>
      <input id={key} type="range" min={key === 'night_warmth' ? 0 : 1} max={100}
        value={draft[key]} className="block h-8 w-full cursor-pointer accent-primary"
        onChange={(e) => update({ [key]: e.target.valueAsNumber })} />
    </div>
  )

  return (
    <CardContent className="p-6 space-y-4">
      <div className="flex items-center justify-between">
        <div className="flex items-center gap-3">
          <div className="w-10 h-10 rounded-xl bg-primary/10 flex items-center justify-center">
            <Moon className="h-5 w-5 text-primary" />
          </div>
          <div>
            <p className="font-medium">Panel brightness</p>
            <p className="text-sm text-muted-foreground">
              Set a level or dim overnight
              {initial.enabled && initial.current_brightness > 0 ? ` · currently ${initial.current_brightness}%` : ''}
            </p>
          </div>
        </div>
        <Switch
          aria-label="Control panel brightness"
          checked={draft.enabled}
          disabled={saving}
          onCheckedChange={(enabled) => {
            update({ enabled })
            if (!enabled && initial.enabled) void save({ ...initial, enabled: false })
          }}
        />
      </div>

      {draft.enabled && (
        <fieldset disabled={saving} className="min-w-0 space-y-4">
          <div className="grid grid-cols-3 gap-1 rounded-xl bg-muted p-1" role="group" aria-label="Brightness mode">
            {(['fixed', 'clock', 'solar'] as const).map(mode => (
              <button key={mode} type="button" aria-pressed={draft.mode === mode}
                className="rounded-lg py-2 text-sm font-medium text-muted-foreground aria-pressed:bg-background aria-pressed:text-foreground aria-pressed:shadow-sm"
                onClick={() => update({ mode })}>
                {{ fixed: 'Fixed', clock: 'Clock', solar: 'Sunrise & sunset' }[mode]}
              </button>
            ))}
          </div>
          {draft.mode === 'solar' && <p className="text-sm text-muted-foreground">
            The panel dims and warms through twilight, then returns to daytime levels at sunrise.
            {initial.mode === 'solar' && initial.clock_fallback
              ? ' Location unavailable. Using the fallback hours below.'
              : ' Without a location, the panel follows the clock.'}
          </p>}
          <div className={`grid gap-x-6 gap-y-2 ${draft.mode === 'solar' ? 'md:grid-cols-3' : draft.mode === 'clock' ? 'sm:grid-cols-2' : ''}`}>
            {slider('day_brightness', draft.mode === 'fixed' ? 'Brightness' : 'Day brightness')}
            {draft.mode !== 'fixed' && slider('night_brightness', 'Night brightness')}
            {draft.mode === 'solar' && slider('night_warmth', 'Night warmth')}
          </div>
          {draft.mode !== 'fixed' && <details key={draft.mode} open={draft.mode === 'clock'}>
            <summary className="cursor-pointer text-sm font-medium">{draft.mode === 'solar' ? 'Fallback hours' : 'Night hours'}</summary>
            <div className="mt-3 grid grid-cols-2 gap-4 sm:grid-cols-3">
              <div className="space-y-1.5">
                <Label htmlFor="night-start">Night starts</Label>
                <Input
                  id="night-start"
                  type="time"
                  value={toTime(draft.night_start_hour, draft.night_start_minute)}
                  onChange={(e) => {
                    const [h, m] = fromTime(e.target.value)
                    update({ night_start_hour: h, night_start_minute: m })
                  }}
                />
              </div>
              <div className="space-y-1.5">
                <Label htmlFor="night-end">Night ends</Label>
                <Input
                  id="night-end"
                  type="time"
                  value={toTime(draft.night_end_hour, draft.night_end_minute)}
                  onChange={(e) => {
                    const [h, m] = fromTime(e.target.value)
                    update({ night_end_hour: h, night_end_minute: m })
                  }}
                />
              </div>
              <div className="space-y-1.5">
                <Label htmlFor="fade-minutes">Fade (min)</Label>
                <Input
                  id="fade-minutes"
                  type="number"
                  min={0}
                  max={180}
                  value={draft.fade_minutes}
                  onChange={(e) => update({ fade_minutes: clamp(e.target.valueAsNumber, 0, 180) })}
                />
              </div>
            </div>
          </details>}
          <div className="flex justify-end">
            <Button disabled={!dirty || saving} onClick={() => void save(draft)}>
              {saving ? 'Saving…' : 'Save brightness'}
            </Button>
          </div>
        </fieldset>
      )}
    </CardContent>
  )
}

export default function BrightnessScheduleCard() {
  const { data, error, isLoading, setData } = useFetch<BrightnessScheduleResponse>('/brightness_schedule')

  return (
    <Card>
      {isLoading && !data ? (
        <CardContent className="p-6"><Skeleton className="h-10 w-full" /></CardContent>
      ) : error || !data ? (
        <CardContent className="p-6 text-sm text-muted-foreground">Could not load brightness schedule.</CardContent>
      ) : (
        <BrightnessScheduleForm
          key={JSON.stringify(data)}
          initial={data}
          onSaved={setData}
        />
      )}
    </Card>
  )
}
