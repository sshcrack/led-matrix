import { useCallback, useEffect, useRef, useState } from 'react'
import { useApiUrl } from '~/components/apiUrl/apiUrlContext'

/**
 * GET a JSON resource and keep it fresh without flicker.
 *
 * Unlike `useFetch`, `refresh()` keeps the previous data on screen while the
 * request runs, and `pollMs` re-fetches while the tab is visible so several
 * clients (phone + desktop) stay in sync.
 */
const REQUEST_TIMEOUT_MS = 8000

export function useResource<T>(path: string | null, opts: { pollMs?: number; retryMs?: number } = {}) {
  const apiUrl = useApiUrl()
  const [data, setData] = useState<T | null>(null)
  const [error, setError] = useState<Error | null>(null)
  const [loaded, setLoaded] = useState(false)
  const [lastOk, setLastOk] = useState<number | null>(null)
  const seq = useRef(0)
  const pending = useRef(false)

  const load = useCallback(async (signal?: AbortSignal) => {
    if (!apiUrl || !path) return
    const mine = ++seq.current
    pending.current = true
    // A matrix that dropped off the network can leave a request hanging; give up so the UI can say so.
    const timeout = new AbortController()
    const timer = window.setTimeout(() => timeout.abort(), REQUEST_TIMEOUT_MS)
    const onAbort = () => timeout.abort()
    signal?.addEventListener('abort', onAbort)
    try {
      const res = await fetch(apiUrl + path, { signal: timeout.signal })
      if (!res.ok) throw new Error(`${path} → ${res.status}`)
      const json = (await res.json()) as T
      if (mine === seq.current) { setData(json); setError(null); setLastOk(Date.now()) }
    } catch (e) {
      if (signal?.aborted) return
      const err = (e as Error).name === 'AbortError' ? new Error(`${path} timed out`) : (e as Error)
      if (mine === seq.current) setError(err)
    } finally {
      window.clearTimeout(timer)
      signal?.removeEventListener('abort', onAbort)
      if (mine === seq.current) { pending.current = false; setLoaded(true) }
    }
  }, [apiUrl, path])

  useEffect(() => {
    const controller = new AbortController()
    // eslint-disable-next-line react-hooks/set-state-in-effect -- initial fetch on mount / path change
    void load(controller.signal)
    return () => controller.abort()
  }, [load])

  // Only retry one-shot catalogue reads after a failure. Never replay a mutation.
  const pollMs = opts.pollMs ?? (error ? opts.retryMs : undefined)
  useEffect(() => {
    if (!pollMs) return
    // A six-second poll must not supersede every eight-second timeout.
    const id = window.setInterval(() => {
      if (!pending.current && document.visibilityState === 'visible') void load()
    }, pollMs)
    return () => window.clearInterval(id)
  }, [pollMs, load])

  // Coming back online (or to the tab) should not wait for the next poll tick.
  useEffect(() => {
    if (!pollMs) return
    const retry = () => { if (document.visibilityState === 'visible') void load() }
    window.addEventListener('online', retry)
    document.addEventListener('visibilitychange', retry)
    return () => {
      window.removeEventListener('online', retry)
      document.removeEventListener('visibilitychange', retry)
    }
  }, [pollMs, load])

  const refresh = useCallback(() => load(), [load])
  return { data, error, lastOk, loading: !loaded, refresh, setData }
}
