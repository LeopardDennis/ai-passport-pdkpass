<p align="right">
  <a href="CHANGELOG.zh_CN.md">简体中文</a> · <strong>English</strong>
</p>

# Changelog

## Unreleased

- Disable the unused BLE/NimBLE stack in the main application and consolidate calendar and session-result synchronization onto one shared background worker to reclaim internal SRAM and flash headroom. Replace flat Jolpica inter-request delays with a 10-token bucket, short-TTL same-round date reuse and larger bounded page sizes (5 drivers, 8 constructors) to cut standings refresh latency and Wi-Fi radio active time while staying within API rate limits; reuse LVGL widgets in place across home, track-detail and session-result navigation.

- Use a masked single-line editor for setup Wi-Fi passwords with a Show password option. Follow FMO's scripted submission and clear the previous password when switching networks. Verify the strong-password prompt on an iPhone after installing the update.

- Keep scheduled sessions and reminders when OpenF1 returns a partial weekend, and continue checking for missing results. Read one set of round metadata for the home, track and results pages and load driver profiles only for the selected podium.
- Keep the last results cache when flash reads or migration allocations fail and retry the load. Follow up when an automatic sync crosses Beijing midnight or a race deadline, and refresh the calendar and both standings after the year rolls over.

- Accept up to 32 drivers in championship standings and retain earlier cached standings. Exclude the Wi-Fi password field from native form submission while still sending it through the setup script.

- Automatically open the Wi-Fi QR page when the provisioning hotspot becomes active, even after delayed/coalesced status updates. Keep provisioning visible during connection and time-sync updates while the hotspot remains active; repeated updates preserve the manual-info selection.

- Preserve discovered meeting IDs and match legacy result caches using verified session identities. Reject same-season calendar responses that omit known meetings or shrink the race list. Distinguish busy schedule reads from missing data and retry page rendering without replacing the last complete detail view. Schedule calendar, driver and team automatic refreshes independently; access-restricted calendar/points requests back off for 30 minutes while successful domains retain their normal deadlines.

- Reduce iOS password prompts on the setup page by using a CSS-masked text field where supported. Keep entry disabled until masking is configured; fall back to a native password field on unsupported browsers. Actual iPhone AutoFill behavior remains subject to device verification.

- Resolve cached session start times by year and session ID when the fallback calendar has no meeting ID, so detail and home pages can use already downloaded FP2/FP3 schedules. If a result exists but its start time is unavailable, show RESULT READY instead of TIME TBD. Keep persisted cache formats unchanged.

- Align the Wi-Fi form with FMO: use unnamed inputs and a scripted POST while retaining native password masking, to reduce iOS login/autofill cues. Keep the existing connecting page, prevent duplicate submissions, and allow retry after HTTP errors or interrupted requests. iPhone popup behavior still requires device verification.

- Increase the UI worker stack from 3 KB to 6 KB after a device trace confirmed a stack-protection reset when opening session results. Reserve room for nested page rendering, LVGL and C-library formatting calls; this costs 3 KB of additional system RAM.

- Use month-first home dates consistently across month boundaries (for example, `OCT 31-NOV 02`), matching same-month dates such as `SEP 04-06`. Fit long dates on one centered line while preserving glyph height and the underlying cached dates.

- Show nearby Wi-Fi networks in a compact scrollable list with about six visible rows and up to twelve distinct scanned SSIDs, ordered by signal strength. Size the JSON buffer for twelve fully escaped SSIDs. Remove the new-password hint and request autocomplete/correction off for the existing Wi-Fi password; system password-manager prompts remain browser-controlled.

- Normalize the phone Wi-Fi form spacing: 24 px between sections, 12 px between network options and 8 px between field labels and inputs. Give the submitted/connecting page consistent outer padding and separation between its badge, heading and instructions.

- Center the three result-status messages as a group with equal vertical spacing, preserving their text, fonts and colors.

- Result podiums cache session-specific names, teams and team colors independently of standings. Identical profiles are shared within a bounded 48-entry table; transfers preserve historical team identities. Version 2/3 caches retain classifications and receive missing details through the existing background/manual sync, without replaying result sounds. Failed responses preserve the previous podium. Missing legacy details are labeled explicitly, and team text uses a readable foreground and fitted width.

- Cache all published session start times during the existing calendar sync, including FP2, FP3 and Sprint, without waiting for the results discovery window. Retain cached times on missing data or failed responses, respect explicit cancellations and ALERTS OFF, and refresh the page when any session data changes, including changes outside the legacy three times. Identical data does not trigger a redraw or another schedule write. Reuse persistent schedule storage and existing requests; leave result-fetch timing unchanged.

- Use two columns on track-page session rows: keep names aligned on the left and center start times or unknown/cancelled states within the right column. Retain the existing row geometry and font.

- Keep long home-page country names such as UNITED STATES in the title font, fitting their width while retaining at least 24-pixel font height instead of falling back to small body text. Preserve the full name and surrounding layout.

- Give the six home-page progress segments a fixed red-to-yellow sequence: red, red-orange, orange, gold, yellow and pale yellow. Unreached segments stay off-white; retain segment geometry, fill thresholds and the current/total race label across all circuit themes.

- Replace NETWORK BACK with a persistent, default-on BEEP switch. Keep long-OK return and the four-row layout. Muting is silent; enabling plays one confirmation. BEEP controls key cues independently from ALERTS; both off mute all application sound cues. Save settings on the worker with bounded failure retries.

- Prepare the release firmware: remove battery-profile restoration progress, Wi-Fi idle/retry scheduling messages, HTTP reconnect/recovery progress and heap snapshots. Retain actionable failure reports and the original-cell battery repair.

- Restore missing or mismatched CW2017 battery parameters at startup using the official original-cell profile. Verify sleep mode, all 80 written bytes and the update flag before activating the gauge; wait at most five seconds for valid SOC. Retry failed initialization at most once a minute on visible-screen samples. Remove the previous five-minute invalid-SOC reset loop and retain real percentage reporting.

- Remove the tilde before the home-page date while the clock is estimated; retain date display and time synchronization behavior.

- Cancel queued or streaming session reminder audio when ALERTS turns off, and recheck the setting before showing a delayed reminder or playing its sound. Re-enabling alerts does not resume cancelled audio; button sounds remain enabled.

- Keep the track-page design while showing every scheduled session in three-row pages, with button hints and no page counter. Up/down selects a session and pages without wrapping or requesting data; OK opens that session directly. Default to the latest completed session (or next known start), retain the selection on return and background updates, and show cached Beijing times or explicit unknown/cancelled states.

- Use the selected circuit theme for the results-page background and side rails, matching the track page. Retain team-colored podium cards and the race-accent session bar; adapt pending-result text contrast to the circuit background.

- Resume scheduled background sync after a failed automatic Wi-Fi reconnect or
  loss of a previously synchronized link. Retry a bounded saved-network scan
  every five minutes with the radio off between attempts, independently of
  display/key activity. Setup and explicit cancellation stop the retry; cold-boot
  connection failures retain their manual-retry behavior.

- Brighten Yas Marina with a muted violet background (#76538F) and ice teal
  accent (#91E0D6), improving card and highlight visibility while distinguishing
  the palette from Monza and Monaco. Apply the shared circuit palette to bundled,
  downloaded and cached calendars in both seasons; preserve readable text colors.

- Improve the Sakhir GP outline on the track card: use a landscape rotation,
  preserve corners within the existing 48-segment budget, and use a two-pixel
  stroke so parallel straights and hairpins remain readable. Keep the original
  licensed GP coordinates and verify shape error within one display pixel.

- Display the relocated 2026 R16 as MALAYSIA / SEPANG. Resolve OpenF1's
  Kuala Lumpur circuit alias and normalize Sepang's physical country without
  changing provider query identity. Retain BAHRAIN GP as the track-page event
  title, distinct from the MALAYSIA venue. Seed meeting 1308 for offline-calendar
  session lookup; cached aliases normalize on load. Preserve real Sakhir/Bahrain.

- Refresh only driver standings when short OK is pressed on the driver page,
  and only constructor standings on TEAM POINTS. Keep outcomes and 60-second
  cooldowns independent; serialize accepted manual requests through cleanup.
  Background automatic sync still refreshes both tables. A manual points failure
  reports failure for the selected table instead of a combined partial update.

- Retry a GET once on a fresh connection after a pre-response transport failure.
  Keep API pacing, the original 30-second request deadline and the 120-second
  manual deadline. Do not replay received headers/body, rate-limited responses,
  TLS allocation/certificate failures or invalid data; persistent failures retain
  failure reporting and complete cached tables.

- Reduce TLS peak RAM use by removing the extra current-season copy, delaying
  calendar publication snapshots until GETs finish, and fetching manual driver
  points into a compact roster. Release TLS before assembling persisted updates;
  preserve complete caches on failures. Keep standard 16 KB incoming TLS records
  and certificate verification.

- Bound every HTTP network request to 30 seconds, including repeated header
  waits and trickling bodies; retain the 120-second manual-operation deadline
  and cooldown pacing. Release failed TLS clients, preserve caches, and log
  only static API resource labels, automatic/manual origin and elapsed time.

- Retain compatible downloaded calendars, driver/team points, results, reminder
  schedules, ALERTS and other settings, saved time and Wi-Fi credentials across
  firmware upgrades and restarts. Ignore the legacy firmware owner marker;
  recover known unreadable NVS formats only in the affected partition.
  Keep protected factory regions and per-snapshot validation unchanged.

- Stop button polling and release the ADC after all keys and pending gestures
  are idle. Use the shared GPIO0 low-level interrupt/light-sleep wake to resume
  the existing 20 ms gesture state machine. Preserve click/double/long events,
  startup-held keys and serialized diagnostic reads; fall back to polling if
  wake setup fails. Add host coverage using the actual button component.
  Device wake reliability and battery savings remain unverified.

- Finish queued manual results refreshes when an automatic fetch saves the same
  session, avoiding a duplicate download. Publish manual completion before
  notifying the results page so the footer stops showing `SYNCING`.

- Place `WI-FI SETUP` above `RETRY WI-FI` in the network menu.

- Show `COMPLETED` on home when the selected round has no next session.

- Reconnect saved Wi-Fi for manual standings/results refreshes, retaining queued
  work within its original deadline and holding radio power until cleanup.
- Pace OpenF1/Jolpica requests across both workers and wait out server cooldowns
  within a manual refresh deadline. Accept identical driver records while
  rejecting conflicts; distinguish invalid JSON from rejected data in logs.
- Store season, standings, results and reminder blobs in a dedicated 64 KB NVS
  partition at `0x310000` to avoid filling the 24 KB system/credential NVS
  partition.

- Add pixel-font glyphs for accented E and U in driver surnames, including
  lowercase API variants, so Hülkenberg and Pérez render from existing caches.

- Keep the network menu fourth action as `BACK`, with no maintenance pages.
- Reuse one same-origin HTTPS client within a serialized refresh, releasing it
  on error, origin changes, before cache writes and at transaction end.
- Use playback-only I2S/DAC audio for PDKPASS cues, without an RX channel.
- Remove legacy single-network Wi-Fi import and its key-cleanup module. Load
  only the current profiles blob; missing or invalid profiles require setup.
- Show the actual remaining manual-sync cooldown and reject invalid numeric
  identifiers, duplicate sessions/podium entries and mismatched meetings.

- Record manual and automatic successful checks separately for calendar, results,
  driver points and team points. Count validated unchanged responses, retain old
  calendar/results dates, and advance only successful tables on partial updates.
- Pause manual-sync polling while the screen is dark and refresh the latest
  status immediately after successful key/reminder wake-up.
- Roll back codec interfaces and I2S channels on every audio initialization
  failure, close partially opened streams, and retry initialization/open on a
  new cue after at least 60 seconds.

- Retry failed results-cache saves locally after 60 seconds, independently of
  connectivity and scheduled downloads. Retry shortly when the shared transaction
  is busy, stop after a successful commit, and retain manual save-failure feedback.

- Recover network initialization/task allocation failures through explicit retry
  or setup, without orphan queues or duplicate Wi-Fi resources.
- Retain and coalesce UI updates until the LVGL lock and cached snapshots are
  available. Copy transient setup strings before notifying the UI worker.
- Bound manual results/points refresh to 120 seconds from acceptance, including
  shared HTTP waits. Show `SYNC TIMEOUT`, stop expired requests, preserve cached
  results and reliably publish terminal status after worker cleanup.
- Copy season snapshots directly into persistent UI storage, removing the
  season-sized local buffer from the task stack.

- Prepare release firmware by removing charging-diagnostic and USB screenshot
  code, variants, I2C scanning, progress logs and heap sampling. Keep essential
  warnings/errors, battery display and native simulator checks.

- Short OK on results refreshes only the displayed session (FP1, FP2, FP3,
  sprint qualifying, sprint, qualifying or race), preserving other results.
  Name that session in sync feedback.

- Reject manual refresh when a results or season worker failed to start. Clear
  the orphan event queue, preserve readable caches, allow startup retry, and
  log heap diagnostics for allocation/task creation failures.

- Balance home pagination spacing: move and shorten the session card, and lower the progress bar while retaining centered session text.

- Center home session text vertically in its time card by moving it up 1 px.

- Show the selected round's next upcoming session and Beijing start time on home, using discovered schedules with calendar fallback. Skip cancelled/started sessions and refresh at session starts; show clock/schedule status when unavailable.

- Clarify calendar, race-detail and network-menu footer actions with
  OK:VIEW, OK:VIEW and OK:GO. Use HOLD:CANCEL while retrying Wi-Fi
  and OK:MENU HOLD:MENU after failure, matching the shared key:action format.

- Fit long footer hints horizontally within the ticket while preserving text
  height and centering. Show the full results/points navigation hints and
  points synchronization/cooldown messages; restore normal width when a
  shorter message replaces them. Reserve 4 px of space on each side inside
  the footer border.

- Raise the cue for a newly saved session result to 70% volume. Button cues
  remain at 50%, and session reminders remain at 80%.

- Short OK on results refreshes only the selected round, including corrections
  to cached podiums. Short OK on either points page refreshes driver and team
  standings without reloading the calendar. Keep cached data visible, show
  progress and outcome in the footer, and limit repeat requests to once a minute.

- Play a distinct short cue when each session's podium is downloaded from
  OpenF1 and saved for the first time. Restored cache, session discovery, and
  failed downloads stay silent; reminder audio takes priority. The saved
  `ALERTS` switch also controls this cue without muting button sounds.

- Redesign the local Wi-Fi setup page with the PDKPASS colors and an English
  mobile form. Scan nearby 2.4 GHz networks before starting the setup hotspot,
  list up to five real SSIDs by signal strength, and retain manual entry when
  scanning fails or the desired network is not listed. Match the connection
  progress page to the new design.

- Show a QR code for the device's current WPA2 setup hotspot as the first Wi-Fi
  setup screen. Short OK switches between scanning and the existing manual
  SSID/password/browser instructions; long OK returns to NETWORK. Keep the
  countdown and existing pixel typography on both screens, and fall back to
  manual instructions if QR generation fails.

- Add an opt-in battery diagnostic image with read-only CW2017 samples every
  60 seconds, including while dark. Report raw SOC, the percentage shown on
  screen, the fractional SOC byte, voltage and its change since the previous
  valid sample, mode, and read failures without changing charge settings.
  Normal builds keep diagnostics off; charger termination remains unverified.

- Remove default driver points from all bundled calendars. Show pending data
  until a downloaded cache is available; retain successful offline caches and
  clear the recognizable old default standings from v1/v2 caches without
  discarding their calendars. Add migration and first-use UI coverage.

- Keep the team-points heading at the same 16 px font size as driver standings,
  fitting long titles horizontally instead of switching to small text.

- Replace home long-DOWN calendar access with a `TEAM POINTS` page. Show five
  constructor rankings per page with team colors; UP/DOWN scroll, long OK returns
  home and short OK stays. Download authoritative Jolpica constructor totals in
  bounded pages, preserve valid data on failures and persist an independent,
  season-isolated cache. Keep driver standings on long UP and race browsing on
  short UP/DOWN. Add pending-data, pagination and simulator coverage.

- Redesign the session reminder with a fixed red alert header, a prominent
  circuit name and countdown, and a session/time panel. Use each circuit's
  background and accent. Give Mexico City and Lusail lighter accents against
  their dark backgrounds so home, detail, results, and reminder accents remain distinct.
  Choose readable text and battery ink on bright status bars. Keep the
  15-second notice and any-key dismissal.

- Give the four network/settings actions single-line cards with centered text
  and wider row gaps, removing cramped secondary labels.

- Add locally scheduled ten-minute reminders for every actual session, using
  the approved three-second melody at 80% and a 15-second display notice.
  Preserve 50% button cues. Any key dismisses without navigating; NETWORK has
  a persisted ALERTS toggle. Cache API start times, cancellation and delivery
  identities for offline operation with a valid clock and restart deduplication.
  Reuse existing workers and stream PCM from flash. Late sync catches up only
  before the start; missing schedules are never inferred. Device acceptance is pending.

- Switch championship points and standings driver/team metadata exclusively to
  Jolpica. Fetch four drivers per page with bounded responses, pin the source
  round across pages, validate decimal points and duplicate/missing records,
  and use the corresponding Jolpica round date. Preserve cached points on any
  failure. OpenF1 calendar failures and rate limits no longer block same-season
  standings downloads. Keep automatic refresh, retry and offline persistence;
  device acceptance remains pending.

- Clarify the results footer as `UP/DN:PAGE HOLD:BACK`, replacing the
  abbreviated session label with an explicit paging action.

- Follow the CW2017 sleep-to-active sequence (`0x30`, then `0x00`) and check
  initialization failures, while leaving an already-active gauge running.
  Preserve the reported percentage and existing battery profile; neither charger
  termination nor full-charge accuracy is verified.

- Enter ST7789 controller sleep after screen-off and wake it before restoring
  drawing/backlight, retaining a dark screen if wake fails. Lower the idle CPU
  floor from 80 to 40 MHz. Expire manually selected results priority after 15
  minutes without another request, restoring normal background retry intervals
  while retaining automatic current-weekend result checks. ADC key polling is
  unchanged; actual standby current and battery life still need measurement.

- Show only scheduled sessions when browsing a round's results, skipping
  absent sprint or practice sessions in both directions. Use the calendar's
  weekend format until session metadata is available; downloaded metadata
  overrides it. Hide absent detail rows and move to a visible session when
  an update removes the current one. Keep pending and cancelled sessions.

- Reduce Wi-Fi buffer memory and release the verified peer certificate after
  TLS handshakes, retaining full CA/hostname verification and 16 KB incoming
  records. Fetch podium driver details individually instead of the full grid:
  hardware logs showed 8-10 KB TLS record allocations failing during that step.
  Completed sessions with missing podiums now show synchronization pending,
  not a future result; missing clock/session times have distinct prompts.
  Actual downloads and Wi-Fi compatibility still require device retesting.

- Keep an explicitly requested round ahead of background results work across
  all discovery/podium transactions. Its failed requests retry after five
  minutes while unrelated historical rounds retain daily backoff. A manual
  request received during HTTP now overrides the worker's later deadline,
  instead of waiting behind it. Log each round's discovery/download stage and
  intentional Wi-Fi parking for device diagnostics.

- Trigger button sounds on press, before click recognition or UI rendering.
  Prepare audio on its worker at startup, set volume to 50%, and
  keep the codec open for 250 ms between nearby cues before stopping it.
  Session results now return only on long OK; short OK leaves the page in
  place, matching the updated footer and button guide.

- Enable ESP-IDF dynamic TLS buffers to reduce handshake memory pressure
  observed on hardware (`0x4290` certificate verification and `-0x7F00` SSL
  allocation failures). Retain the full CA bundle, certificate verification,
  16 KB incoming records and 4 KB outgoing records. Successful OpenF1 sync
  still requires a device retest.

- Clarify the home footer as `UP/DN:RACE OK:VIEW`, matching short OK to
  open race details. The season-complete screen prompts race browsing first.

- Add a quiet, two-note pixel-style cue for UP, DOWN, OK, and long-press
  actions. Audio plays on a separate worker, coalesces rapid keys, and closes
  the codec after a short idle interval so button handling and display sleep stay responsive.

- Fit all bundled home race names to the available width while retaining a
  readable height, including Australia, the Netherlands and Saudi Arabia.
  Show Spa-Francorchamps as `SPA` in the UI. Fit the bottom action hint and
  center its visible text with equal margins inside the ticket.

- Fit each track-detail header within its title ticket instead of shrinking
  longer circuit and round labels to the tiny 8 px font. Use the same font and
  visible height for all 47 bundled detail titles, fitting long names only in
  width. Center the separating dot vertically with the letters.

- Make the track-title separator easier to see. Give podium driver names a
  full line beside the position number; put each three-letter code beside the
  team on the second line so longer names remain visible.

- Show given names with surnames on podium rows, including `MAX VERSTAPPEN`.
  Fit longer full names within one line. Keep surnames on the standings page
  and migrate saved season snapshots so cached calendars and standings survive
  the added given-name field.

- Tint podium team names with a readable dark or light shade of each team's
  color, including Mercedes blue, distinct from driver names while retaining
  the card backgrounds.

- Use the same full-height, width-fitted round title on result pages as on
  track-detail pages, with the separator centered vertically for every race.

- On the home screen, short UP/DOWN browses the previous/next race; long
  UP opens driver standings and long DOWN opens the calendar. OK opens the
  displayed race. After 90 seconds of inactivity turns the screen off, the
  next wake shows the current weekend again.

- Let an explicitly opened historical race retry session discovery or an
  unfinished podium after five minutes, even when background backfill is
  waiting for its daily retry. Waking on the result/detail page requests that
  race again. This addresses a photographed R13 FP1 waiting screen after a
  transport timeout without increasing retries for every historical round.
  Failed OpenF1 requests now log the endpoint name without query parameters,
  so a future timeout can be attributed to sessions, drivers, or results.

- Show `RESULT PENDING` before a weekend has ended and `SYNC PENDING` for
  uncached past results while Wi-Fi is online. A connected radio alone no
  longer claims that an OpenF1 request is actively fetching.

- Stream OpenF1 results and championship driver arrays one item at a time,
  including session discovery and podium driver details. This removes the
  whole-response 16 KB reallocation that failed on hardware after an HTTP 200
  with only 7.7 KB of contiguous heap available. Keep existing response
  validation and retry behavior; successful sync still needs device testing.

- Add failure-only HTTP and post-download parsing diagnostics: identify the
  failing stage, status, error, response size, free/largest heap before and
  after client cleanup, and the boot-wide low-water mark. Cover successful,
  truncated, oversized, malformed, rate-limited, transport and allocation
  paths with deterministic host fault injection; leave the suspected HTTPS
  memory issue unresolved until device measurements are available.

- Scope network-menu sync dates to the active season. After an offline year
  switch, a preceding-season date becomes `CAL 2027 NO SYNC` or
  `RESULT 2027 NO SYNC` instead of appearing to confirm the new season;
  active-season caches without a known date still show `CACHE DATE?`.

- Distinguish a legacy cached calendar or results without a recorded sync date
  from a service that has never cached data. The network menu now shows
  `CAL CACHE DATE?` / `RESULT CACHE DATE?` for undated cache, `NEVER` when
  absent, and the Beijing date after a successful tracked sync.

- Avoid redundant full-screen invalidation during list navigation and repeated
  status/battery updates. In the partial-buffer simulator, moving one standings
  row drops from 76,800 to about 15,848 flushed pixels, and moving the network
  menu selection from 49,984 to about 16,800; unchanged status and battery
  reports flush none. Stop fuel-gauge polling while dark and resume on
  the wake key, without changing the ADC key scan interval.

- Treat time restored after power-off as an estimate: mark its home date with
  `~` and wait for a current-boot time sync before automatic round/year changes.
  Separate `WIFI OK` connectivity from the network menu's persisted dates of
  successful calendar and results updates.

- Spread the 27 circuit background themes apart, especially the formerly similar
  red, blue, teal and green pairs. Give every circuit its own accent color for
  status and selected-calendar elements; the same circuit keeps its colors
  across the 2026 and 2027 calendars. Give 2027 Bahrain a deep plum background
  and Portugal a brighter violet background.

- Bundle the official 2027 date-only calendar (24 rounds, 10 Sprints). Select it
  at Beijing New Year even offline, preserve accepted same-year/newer caches,
  and reuse circuit colors. Unknown times/laps/standings remain pending.
  Use venue-local weekend-end midnight until actual session times are available.
  Add simulator `--year 2027`; leave HTTPS memory fixes out of this change.

- Add a year-independent 27-circuit catalog with stable IDs, shared aliases,
  geometry, lengths and colors. Include offline Portimão, Istanbul, Sakhir and
  Jeddah outlines. Resolve downloaded and cached circuits without depending on
  the previous season. Keep lap counts event-specific and show known lengths
  even when laps are unavailable.

- Stop repeated offline setup updates from waking results and feeding SYNC events
  back into the network worker, which could starve idle time and trigger watchdogs.

- Add display-aware 80–160 MHz power management and automatic light sleep,
  with lit-screen, network-setup and USB-console safeguards. Replace periodic
  LVGL ticks with monotonic time and suppress drawing while dark without
  stopping Beijing schedule timers. Keep ADC polling at 20 ms; no deep sleep.
- Park idle Wi-Fi only after both services finish near-term work, serialized
  against HTTP transactions. Reconnect at service deadlines or uncached-page
  requests; failed/cancelled networking stays offline. Bound initial NTP to
  60 seconds. Preserve manual setup and its three/ten-minute expiry limits.

- Enlarge compact bitmap text by 25% in width and about 50% in height throughout
  network setup, status, schedules and results. Show five single-line calendar
  rows and five standings rows per page, with shorter hints and wider driver
  names. Add inner text spacing; fit long calendar entries without wrapping.

- Use a fresh eight-character WPA2 setup password with unambiguous uppercase
  letters and digits. Start the radio before drawing hardware random bytes.

- Move the manual setup hotspot to `192.168.9.1/24`, including its gateway,
  DHCP subnet and on-device browser instructions.

- Add a home long-OK network menu with separate saved-network retry and manual
  setup actions. Scan saved networks once, then power down Wi-Fi on failure.
  Hotspots expire after three idle minutes or ten total minutes; cancellation
  stops networking, and successful IP acquisition/persistence closes setup.
  Keep normal display sleep and show the setup countdown without resetting it.

- Fix first-time Wi-Fi setup getting stuck before connection: skip the idle
  disconnect wait and drain active attempts through a station-stop barrier.
  Retain the five saved networks and save new credentials only after an IP is
  obtained. Show setup errors for authentication, missing networks, security,
  connection/IP timeouts and saving failures. Switching an active attempt may
  briefly interrupt the setup hotspot; reconnect the phone to retry.

- Restore all 23 rounds in the bundled 2026 calendar, including R1-R12 dates,
  Beijing session times and track metadata. The simulator now shares that data.
  Repair the legacy R13-R23 cache without discarding updated schedules or standings;
  leave other seasons and downloaded calendar shapes unchanged. Rename the list
  to `SEASON CALENDAR` because it also includes past races. Historical podiums
  still require online synchronization before they are available offline.

- Fix startup rendering stalls by budgeting 64 KB for LVGL objects and temporary
  text-transform layers; use the same budget in the native UI memory regression.

- Keep low-battery warnings visible on red status bars using a contrasting outline
  and light interior; sleep the network worker until an event or active deadline.

- Replaced battery text with a rounded, level-filled icon and inset percentage
  digits; unknown readings show an empty outline. At 0–20% the digits and remaining fill
  use a red warning on a light interior; 21–100% uses the normal theme color.
  Simulator battery defaults to a synthetic 88 and supports `--battery -1..100`.
- Centered network text, date and battery inside the status background, excluding
  borders and shadows; added simulator pixel regression checks.
- Remember up to five Wi-Fi networks across power cycles, prefer the last
  successful network, and try alternatives after disconnection. Import legacy
  credentials and retry saved networks while setup has no connected phone.
- Added host tests for Wi-Fi profile validation, updates, eviction and retry order.
- Fixed standings scheduling at race end + 30 minutes and bounded retries after
  failed synchronization; retained confirmed schedules after partial downloads.
- Prioritized current-weekend results, isolated historical retry deadlines,
  migrated result cache v2 to v3 without discarding podiums, and serialized
  season/results transactions to prevent stale writes during season changes.
- Streamed season JSON one object at a time, grew bounded small-response buffers
  on demand, and shared HTTP rate-limit backoff across the two data services.
- Made setup passwords random, rejected overlapping provisioning submissions,
  committed only the tested credentials, and kept a clock synchronized during
  this boot usable across Wi-Fi reconnects; added an NTP error state.
- Reused visible calendar/standings rows, sampled battery data outside LVGL,
  dispatched buttons through a queue, stopped idle timer polling after screen-off,
  and made bounded USB screenshot capture an opt-in debug feature.

- Reworked the bilingual GitHub project READMEs around the PDKPASS experience,
  added production-UI simulator captures for three contrasting rounds, and
  surfaced the controls, app-free setup, simulator, build path, documentation,
  project status, and disclaimer from the repository landing page.
- Made each race-detail session row state-aware: upcoming sessions retain their
  Beijing start time, while completed, pending, cancelled, and absent sessions
  show `RESULT`, `PENDING`, `CANCELLED`, or `NO SESSION` respectively.
- Changed the results podium cards from fixed gold, white, and orange to each
  classified driver's current team colour, with automatic text contrast.
- Replaced the Mac simulator's fixed sample podium with real per-round,
  per-session OpenF1 historical results, asynchronous loading states, and a
  persistent local cache.
- Made the calendar background and status accent follow the currently selected
  circuit theme while browsing rounds with Up and Down.
- Added a native macOS PDKPASS simulator that runs the production LVGL UI and
  navigation with keyboard controls, network-state previews, and PNG capture.
- Auto-fit home-screen country names from their measured pixel-font width so
  long names retain side margins instead of being clipped on the narrow screen.
- Added 23 distinct circuit-based background themes shared by the home and
  race-detail screens, while retaining the original blue within the season.
- Replaced ambiguous `UP/DN` navigation hints with complete `UP/DOWN` labels.
- Rebuilt every PDKPASS screen around the approved pixel race-pass artwork,
  including paper-ticket shadows, UNSCII type, race-themed gradients, per-race
  accent panels, a circuit-outline detail card, and overflow-safe compact rows.
- Replaced the shared approximate circuit drawing with distinct offline,
  low-resolution outlines for all 23 rounds of the 2026 season, selected by
  circuit name so calendar round changes do not mislabel known tracks.
- Replaced the hardware demo menu with the offline-first PDKPASS application:
  next-race dashboard, current-season calendar, full driver standings, race
  details, race-specific colours, battery status, and idle backlight control.
- Added a hardware-independent PDKPASS navigation state machine and host tests,
  plus fork-owned bilingual product READMEs and an official-data snapshot note.
- Added the read-only `FAP_SCREENSHOT_V1` serial capture service required for
  verified AI Passport community release covers.
- Added app-free browser provisioning, persisted Wi-Fi after connection
  verification, six-hour network time synchronization, offline time fallback,
  Beijing-time automatic race selection, and a season-complete home state.
- Added delayed, unauthenticated OpenF1 historical-result sync for FP1, FP2,
  FP3, sprint qualifying, sprint, qualifying, and race podiums, with low-rate
  retry, offline NVS caching, and a per-round results screen.
- Added year-aware OpenF1 season synchronization for up to 24 Grands Prix and
  24 drivers, Beijing-midnight and post-race checks, guarded new-year adoption,
  offline season persistence, and a compact year-isolated podium cache.
- Made mini-program BLE install compatibility a template-level invariant: fixed
  protected `cardid`/Recovery partitions, retained the five-second UP-key
  Recovery boot hook, and added CI validation for merged-image structure,
  partition MD5/ranges, the 3 MB app limit, and protected payload exclusion.
- Documented a release-title convention for multi-app releases: name tags as `v<version>-<app-name>` (e.g. `v0.1.0-voice-keychain`) so the release title carries the version and the app, and confirm the title after the release is published so a release list is scannable by app.
- Added a post-release follow-up workflow: an `issue-suggestions` skill for filing user feedback as issues against the upstream project, an `experience-pr` skill for submitting reusable development experience as a documentation PR, a `docs/experiences/` directory for per-entry experience files, and supporting `project-completion`, `file-issues`, and experience-index documents.
- Simplified the tracked repository root: moved GitHub-recognized community documents into `.github/`, moved the changelog into `docs/`, updated every reference, and added a root-document allowlist to repository checks.
- Repository-wide language policy: every maintained Markdown default `.md` file is English, Simplified Chinese uses a paired `.zh_CN.md`, and both provide language switches. Static checks reject missing peers, missing switches, and Chinese prose in English defaults.
- Phase one of the AI development workflow: streamlined task-based context routing, unified local/CI validation, added PR checks and a template, and committed the dependency lock for reproducible builds.
- PR review fixes: pinned GitHub Actions to full commit SHAs, split build/release jobs by least privilege, disabled persisted sync checkout credentials, added Feature Request and Usage Question forms, clarified private security-report fallback, and corrected stale README, CI-trigger, and branch descriptions.
- Changed commit titles, PR titles, and PR bodies from Chinese-default to English; updated the Chinese punctuation rule so it no longer applies to PR descriptions.
- Reworked `build-firmware.yml` to pass `SDKCONFIG_DEFAULTS=sdkconfig.defaults`, enable `partitions.csv`, preserve the 8 MB image header, merge a flashable `FoloToy-AI-Passport-full.bin`, publish only that artifact, and use Actions cache v5.
- Integrated upstream PR #6 to resolve PR #4 conflicts: Wi-Fi, Bluetooth LE, radio lifecycle, and low-power demos; a 3 MB factory partition; build/menu/configuration updates; hardware-guide coverage; and bilingual capability tables.
- Defined English imperative Conventional Commit formatting for both commits and PR titles.
- Removed stale sync-workflow template comments and generalized an irrelevant Redis TTL rule to cache components.
- Added Chinese punctuation, credential safety, and recoverable file-deletion conventions.
- Expanded source-comment requirements for functions, state, ownership, concurrency, timing, registers, and magic values.
- Removed AI execution instructions from product READMEs so they remain human-facing product and repository overviews.
- Added `docs/development/agent-guide.md` as the focused AI workflow guide.
- Updated `AGENTS.md`, `docs/INDEX.md`, and the development index for the agent guide.
- Documented why the root README path is reserved for fork owners and how GitHub README precedence supports it.
- Created `main-update` from the upstream-aligned baseline and combined the repository-structure, firmware-CI, and upstream-sync work.
- Corrected the merged documentation index, workflow path, project tree, and CI references.
- Moved CI documentation from software design to `docs/development/`.
- Moved fork-only documentation assets from `assets/docs/` to `docs/assets/`.
- Moved the upstream English/Chinese project READMEs under `docs/` and renamed the documentation catalog to `docs/INDEX.md`.
- Initialized `AGENTS.md`, `CLAUDE.md`, and `CHANGELOG.md`.
- Standardized the initial project README language filenames.
- Added the `docs/`, `assets/`, and `skills/` directory structure.
- Moved the upstream hardware guide into `docs/hardware-design/`.
- Standardized subdirectory README capitalization and introduced fork conventions.
- Allowed fork-owned root README and supplemental documentation content on fork `main`.
- Added and documented the fork-only supplemental-document directory.
- Moved the build CI document to its dedicated CI branch before consolidation.
- Documented clean-`main` reasons, the direct-development exception, and Actions enablement for forks.
- Split the original agent rules into contribution, development, and fork documents with a compact root index.
- Updated software-design and project README references for the new documentation structure.
- Added the documentation catalog and task-triggered routing based on the earlier repository model.
- Added bilingual contribution, code-of-conduct, security, and support documents tailored to this ESP-IDF and fork workflow.
