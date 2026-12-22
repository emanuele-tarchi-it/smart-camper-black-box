package scbb.core

/** Ritmo delle richieste al BMS: una alla volta, e le celle solo dopo i dati principali. */
class PollScheduler(
    private val basicPeriodMs: Long = 1500,
    private val cellsPeriodMs: Long = 3000,
    private val responseTimeoutMs: Long = 1000,
    private val dataTimeoutMs: Long = 10_000,
) {
    sealed interface Action {
        data object None : Action
        data class Send(val request: JbdRequest) : Action
        data object LinkTimeout : Action
    }

    private var waiting: JbdRequest? = null
    private var sentMs = 0L
    private var basicSentMs: Long? = null
    private var cellsSentMs: Long? = null
    private var lastBasicOkMs = 0L
    private var cellsAllowed = false

    fun begin(nowMs: Long) {
        waiting = null
        basicSentMs = null
        cellsSentMs = null
        lastBasicOkMs = nowMs
        cellsAllowed = false
    }

    fun next(nowMs: Long): Action {
        if (nowMs - lastBasicOkMs >= dataTimeoutMs) return Action.LinkTimeout
        if (waiting != null) {
            if (nowMs - sentMs < responseTimeoutMs) return Action.None
            waiting = null
        }
        if (cellsAllowed && elapsed(cellsSentMs, nowMs, cellsPeriodMs)) {
            cellsSentMs = nowMs
            return send(JbdRequest.CellVoltages, nowMs)
        }
        if (elapsed(basicSentMs, nowMs, basicPeriodMs)) {
            basicSentMs = nowMs
            return send(JbdRequest.BasicInfo, nowMs)
        }
        return Action.None
    }

    fun onResponse(request: JbdRequest, nowMs: Long) {
        if (request == JbdRequest.BasicInfo) {
            lastBasicOkMs = nowMs
            cellsAllowed = true
        }
        if (waiting == request) waiting = null
    }

    private fun elapsed(since: Long?, nowMs: Long, period: Long) = since == null || nowMs - since >= period
    private fun send(request: JbdRequest, nowMs: Long): Action {
        waiting = request
        sentMs = nowMs
        cellsAllowed = false
        return Action.Send(request)
    }
}

/** Attese crescenti tra i tentativi, azzerate solo da un dato valido. */
class Backoff {
    private var step = 0
    var failures = 0
        private set

    fun nextMs(): Long {
        failures++
        return STEPS[step].also { if (step < STEPS.lastIndex) step++ }
    }

    fun reset() { step = 0; failures = 0 }

    private companion object { val STEPS = longArrayOf(2000, 4000, 8000, 15_000) }
}

enum class BmsStatus(val label: String) {
    NotConnected("BMS non collegato"),
    Searching("Ricerca in corso"),
    Connecting("Mi collego"),
    WaitingData("Attendo dati"),
    Connected("BMS collegato"),
    Stale("Dati vecchi"),
    Retrying("Riprovo tra poco"),
}

/** Un collegamento attivo che non porta dati nuovi non e' "collegato". */
fun shownStatus(link: BmsStatus, dataAgeMs: Long?, staleMs: Long = 5000): BmsStatus =
    if (link == BmsStatus.Connected && (dataAgeMs == null || dataAgeMs > staleMs)) BmsStatus.Stale else link
