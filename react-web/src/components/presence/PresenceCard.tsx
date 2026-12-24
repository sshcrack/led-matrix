import { useEffect, useState } from 'react'
import { House, Plus, Search, Smartphone, Trash2 } from 'lucide-react'
import { toast } from 'sonner'
import useFetch from '~/useFetch'
import { useApiUrl } from '~/components/apiUrl/apiUrlContext'
import { Button } from '~/components/ui/button'
import { Card, CardContent } from '~/components/ui/card'
import { Input } from '~/components/ui/input'
import { Label } from '~/components/ui/label'
import { Switch } from '~/components/ui/switch'

export interface PresenceDevice { mac: string, ip: string, name: string }
export interface PresencePhone {
  mac: string
  name: string
  visible: boolean
  /** Seconds since 1970, like every time here. */
  last_seen: number | null
  since: number | null
  gaps: { from: number, to: number }[]
}

/** Matches the daemon's GET/POST /presence (Presence::Service::status). */
export interface PresenceStatus {
  enabled: boolean
  control: boolean
  away_minutes: number
  guests_until: number | null
  phones: PresencePhone[]
  nobody_home: boolean
  network_ok: boolean | null
  scanning: boolean
  devices: PresenceDevice[]
  this_device: PresenceDevice | null
}

type Patch = Partial<Pick<PresenceStatus, 'enabled' | 'control' | 'away_minutes'>> & {
  phones?: { mac: string, name: string }[]
  guest_hours?: number
}

const LISTED_GAPS = 5

function clock(seconds: number) {
  return new Date(seconds * 1000).toLocaleString(undefined, { weekday: 'short', hour: '2-digit', minute: '2-digit' })
}

function duration(seconds: number) {
  const minutes = Math.round(seconds / 60)
  return minutes < 60 ? `${minutes} min` : `${Math.floor(minutes / 60)} h ${minutes % 60} min`
}

function phoneState(phone: PresencePhone) {
  if (phone.visible) return 'Here now'
  if (phone.last_seen !== null) return `Last seen ${clock(phone.last_seen)}`
  return 'Not seen yet'
}

function describe(status: PresenceStatus) {
  if (!status.enabled) return 'Notices when your phones leave the home network.'
  if (status.phones.length === 0) return 'Add a phone to start.'
  if (status.network_ok === false) return 'The router does not answer, so nobody counts as away.'
  if (status.guests_until !== null) return `Guests until ${clock(status.guests_until)}: the panel follows its power switch.`
  return status.nobody_home ? 'Nobody is home.' : 'Somebody is home.'
}

function PhoneRow({ phone, disabled, onRename, onRemove }: {
  phone: PresencePhone
  disabled: boolean
  onRename: (name: string) => void
  onRemove: () => void
}) {
  const recent = [...phone.gaps].reverse().slice(0, LISTED_GAPS)
  const finishName = (value: string) => {
    const name = value.trim()
    if (name && name !== phone.name) onRename(name)
  }
  return (
    <li className="rounded-xl border p-3 space-y-2">
      <div className="flex items-center gap-2">
        <Smartphone className={`h-5 w-5 shrink-0 ${phone.visible ? 'text-primary' : 'text-muted-foreground'}`} />
        <Input key={phone.name} defaultValue={phone.name} maxLength={60} disabled={disabled} aria-label="Phone name"
          className="h-10 min-w-0 flex-1 text-base sm:text-sm" onBlur={(e) => finishName(e.target.value)} />
        <Button variant="ghost" size="icon" className="h-10 w-10 shrink-0" disabled={disabled}
          aria-label={`Remove ${phone.name}`} onClick={onRemove}><Trash2 className="h-4 w-4" /></Button>
      </div>
      <p className="text-sm text-muted-foreground">{phoneState(phone)}</p>
      {recent.length > 0 && <div className="text-sm">
        <p className="text-muted-foreground">Out of sight in the last 7 days</p>
        <ul>
          {recent.map((gap) => <li key={gap.from}>{clock(gap.from)} – {clock(gap.to)} ({duration(gap.to - gap.from)})</li>)}
        </ul>
      </div>}
    </li>
  )
}

/** Home detection: registered phones on the network decide whether the panel stays on. */
export default function PresenceCard() {
  const apiUrl = useApiUrl()
  const { data: status, error, setData } = useFetch<PresenceStatus>('/presence')
  const [saving, setSaving] = useState(false)
  const enabled = status?.enabled === true
  const scanning = status?.scanning === true

  // Follow the phones while the card is open, faster while a search runs.
  useEffect(() => {
    if (!apiUrl || (!enabled && !scanning)) return
    const timer = setInterval(() => {
      if (document.hidden) return
      fetch(`${apiUrl}/presence`)
        .then((res) => (res.ok ? res.json() : Promise.reject(new Error(res.statusText))))
        .then((next) => setData(next as PresenceStatus))
        .catch(() => undefined)
    }, scanning ? 2000 : 15000)
    return () => clearInterval(timer)
  }, [apiUrl, enabled, scanning, setData])

  // An older daemon has no /presence: show nothing instead of an error.
  if (error || !status || !Array.isArray(status.phones)) return null

  const post = async (path: string, body: Patch) => {
    if (!apiUrl) return
    setSaving(true)
    try {
      const res = await fetch(`${apiUrl}${path}`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(body),
      })
      if (!res.ok) throw new Error(await res.text())
      setData((await res.json()) as PresenceStatus)
    } catch {
      toast.error('Could not save home detection')
    } finally {
      setSaving(false)
    }
  }
  const save = (patch: Patch) => void post('/presence', patch)
  const phones = status.phones.map(({ mac, name }) => ({ mac, name }))
  const isNew = (device: PresenceDevice) => !phones.some((phone) => phone.mac === device.mac)
  const add = (device: PresenceDevice, name: string) => save({ phones: [...phones, { mac: device.mac, name }] })
  const saveMinutes = (value: string) => {
    const minutes = Math.round(Number(value))
    if (!Number.isFinite(minutes) || minutes === status.away_minutes) return
    save({ away_minutes: Math.min(240, Math.max(5, minutes)) })
  }
  const self = status.this_device
  const found = status.devices.filter(isNew)

  return <Card>
    <CardContent className="p-6 space-y-5">
      <label className="flex min-h-10 cursor-pointer items-center justify-between gap-3">
        <span className="flex items-center gap-3 min-w-0">
          <span className="w-10 h-10 shrink-0 rounded-xl bg-primary/10 flex items-center justify-center">
            <House className="h-5 w-5 text-primary" />
          </span>
          <span className="min-w-0">
            <span className="block font-medium">Home detection</span>
            <span className="block text-sm text-muted-foreground">{describe(status)}</span>
          </span>
        </span>
        <Switch checked={status.enabled} disabled={saving} aria-label="Home detection"
          onCheckedChange={(on) => save({ enabled: on })} />
      </label>

      {status.enabled && <>
        <div className="space-y-3">
          {status.phones.length > 0 && <ul className="space-y-2">
            {status.phones.map((phone) => <PhoneRow key={phone.mac} phone={phone} disabled={saving}
              onRename={(name) => save({ phones: phones.map((p) => (p.mac === phone.mac ? { ...p, name } : p)) })}
              onRemove={() => save({ phones: phones.filter((p) => p.mac !== phone.mac) })} />)}
          </ul>}
          <div className="flex flex-wrap gap-2">
            {self && isNew(self) && <Button variant="outline" className="h-10" disabled={saving}
              onClick={() => add(self, 'My phone')}><Plus className="h-4 w-4" /> Add this device</Button>}
            <Button variant="outline" className="h-10" disabled={saving || scanning}
              onClick={() => void post('/presence/scan', {})}>
              <Search className="h-4 w-4" /> {scanning ? 'Searching…' : 'Find devices'}
            </Button>
          </div>
          {!scanning && found.length > 0 && <ul aria-label="Devices found" className="divide-y rounded-xl border">
            {found.map((device) => <li key={device.mac} className="flex items-center justify-between gap-3 p-2 pl-3">
              <span className="min-w-0 text-sm">
                <span className="block truncate">{device.name || 'Unnamed device'}</span>
                <span className="block text-muted-foreground">{device.ip} · {device.mac}</span>
              </span>
              <Button variant="ghost" className="h-10" disabled={saving}
                aria-label={`Add ${device.name || device.ip}`} onClick={() => add(device, device.name || 'Phone')}>Add</Button>
            </li>)}
          </ul>}
          <p className="text-sm text-muted-foreground">
            Sleeping phones can be out of sight for a while. Let this run for a few days and compare the times above with when you were really out before you let it switch the panel.
          </p>
        </div>

        <label className="flex min-h-10 cursor-pointer items-center justify-between gap-3">
          <span className="min-w-0">
            <span className="block font-medium">Turn the panel off when nobody is home</span>
            <span className="block text-sm text-muted-foreground">It comes back on when the first phone returns. The power switch always wins.</span>
          </span>
          <Switch checked={status.control} disabled={saving} aria-label="Turn the panel off when nobody is home"
            onCheckedChange={(on) => save({ control: on })} />
        </label>

        {status.control && <div className="flex flex-wrap items-end gap-3">
          <div className="space-y-1.5">
            <Label htmlFor="away-minutes">Minutes until it goes off</Label>
            <Input id="away-minutes" key={status.away_minutes} type="number" min={5} max={240} defaultValue={status.away_minutes}
              disabled={saving} className="h-10 w-28 text-base sm:text-sm" onBlur={(e) => saveMinutes(e.target.value)} />
          </div>
          <Button variant="outline" className="h-10" disabled={saving}
            onClick={() => save({ guest_hours: status.guests_until === null ? 24 : 0 })}>
            {status.guests_until === null ? 'Guests: keep it on for 24 hours' : 'Guests have left'}
          </Button>
        </div>}
      </>}
    </CardContent>
  </Card>
}
