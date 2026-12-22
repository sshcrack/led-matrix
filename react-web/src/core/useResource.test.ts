import { act, renderHook } from '@testing-library/react'
import { afterEach, expect, it, vi } from 'vitest'
import { useResource } from './useResource'

afterEach(() => {
  vi.useRealTimers()
  vi.unstubAllGlobals()
})

it('retries a failed catalogue read on reconnect and stops once it succeeds', async () => {
  vi.useFakeTimers()
  const fetch = vi.fn()
    .mockRejectedValueOnce(new Error('offline'))
    .mockResolvedValueOnce(Response.json(['garden']))
  vi.stubGlobal('fetch', fetch)
  const { result, unmount } = renderHook(() => useResource<string[]>('/list_scenes', { retryMs: 6000 }))
  await act(() => vi.advanceTimersByTimeAsync(0))
  expect(result.current.error?.message).toBe('offline')
  await act(async () => { window.dispatchEvent(new Event('online')) })
  expect(result.current.data).toEqual(['garden'])
  expect(result.current.error).toBeNull()
  await act(() => vi.advanceTimersByTimeAsync(12000))
  expect(fetch).toHaveBeenCalledTimes(2)
  unmount()
})

it('lets a slow poll reach its timeout before starting another request', async () => {
  vi.useFakeTimers()
  const fetch = vi.fn().mockImplementationOnce((_url, { signal }) => new Promise((_resolve, reject) => {
    signal.addEventListener('abort', () => reject(signal.reason))
  })).mockResolvedValueOnce(Response.json({ enabled: true }))
  vi.stubGlobal('fetch', fetch)
  const { result, unmount } = renderHook(() => useResource('/status', { pollMs: 6000 }))
  await act(() => vi.advanceTimersByTimeAsync(8000))
  expect(fetch).toHaveBeenCalledTimes(1)
  expect(result.current.error?.message).toContain('timed out')
  await act(() => vi.advanceTimersByTimeAsync(4000))
  expect(result.current.data).toEqual({ enabled: true })
  unmount()
})
