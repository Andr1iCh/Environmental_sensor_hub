"use strict";

const pollIntervalMs = 2000;
const requestTimeoutMs = 5000;
const ntpStatus = document.getElementById("ntp-status");
const dataStatus = document.getElementById("data-status");

const ntpDetail = document.getElementById("ntp-detail");
const ntpMessages = {
    synchronized: "Clock synchronized.",
    timeout: "The NTP wait timed out. The hub is measuring using system time, which may be inaccurate.",
    pending: "Waiting for NTP synchronization.",
    unavailable: "NTP status is unavailable."
};

function showNtpStatus(status) {
    const state = Object.hasOwn(ntpMessages, status) ? status : "unavailable";
    if (ntpStatus.dataset.state === state) {
        return;
    }

    ntpStatus.dataset.state = state;
    ntpStatus.title = ntpMessages[state];
    ntpDetail.textContent = ntpMessages[state];
}

const charts = document.getElementById("charts");
const historyStatus = document.getElementById("history-status");
const refreshHistory = document.getElementById("refresh-history");
const refreshStatus = document.getElementById("history-refresh-status");
const rangeButtons = document.querySelectorAll("[data-range]");
const metricIds = ["illuminance", "temperature", "pressure", "humidity"];
const hourMs = 60 * 60 * 1000;
const historyWindows = {
    "15m": hourMs / 4,
    "1h": hourMs,
    "24h": 24 * hourMs,
    "7d": 7 * 24 * hourMs
};
const historyRefreshIntervals = { "15m": 60000, "1h": 10000, "24h": 60000, "7d": 60000 };
const liveRetryMs = 5000;
const numberLabel = new Intl.NumberFormat("en-GB", { maximumSignificantDigits: 7, useGrouping: false });
const timestampLabel = new Intl.DateTimeFormat("en-GB", {
    year: "numeric", month: "short", day: "2-digit",
    hour: "2-digit", minute: "2-digit", second: "2-digit", hourCycle: "h23", timeZoneName: "short"
});
const hourLabel = new Intl.DateTimeFormat("en-GB", {
    hour: "2-digit", minute: "2-digit", hourCycle: "h23"
});
const dayHourLabel = new Intl.DateTimeFormat("en-GB", {
    day: "2-digit", month: "short", hour: "2-digit", minute: "2-digit", hourCycle: "h23"
});
const dateLabel = new Intl.DateTimeFormat("en-GB", {
    day: "2-digit", month: "short"
});
let currentRange = "15m";
let latestReading = "";
let lastHistoryReading = "";
let historyRows = [];
let historyEnd = 0;
let historyRequest;
let historyTimer;
let nextHistoryRefresh = 0;
let historyFailed = false;

function readCsv(csv) {
    const rows = [];
    for (const line of csv.trimEnd().split("\n").slice(1)) {
        const fields = line.trim().split(",");
        if (fields.length !== 5 || fields.some(field => field === "")) {
            continue;
        }
        const time = Date.parse(fields[0]);
        const values = fields.slice(1).map(Number);
        if (Number.isFinite(time) && values.every(Number.isFinite)) {
            rows.push({ time, values, fields });
        }
    }
    return rows;
}

function showMeasurement(csv) {
    const [row] = readCsv(csv);
    if (!row) {
        dataStatus.textContent = "No readings yet.";
        latestReading = "";
        return;
    }

    const timestamp = document.getElementById("timestamp");
    timestamp.dateTime = row.fields[0];
    timestamp.textContent = timestampLabel.format(row.time);
    metricIds.forEach((metric, index) => {
        document.getElementById(metric).textContent = row.fields[index + 1];
    });
    dataStatus.textContent = "";
    latestReading = row.fields.join(",");
}

function plotPoints(rows, metric, maxBuckets) {
    if (rows.length <= maxBuckets * 2) {
        return rows;
    }

    // retain the minimum and maximum in each bucket so brief spikes stay visible
    const points = [rows[0]];
    for (let bucket = 0; bucket < maxBuckets; bucket++) {
        const first = 1 + Math.floor(bucket * (rows.length - 2) / maxBuckets);
        const end = 1 + Math.floor((bucket + 1) * (rows.length - 2) / maxBuckets);
        let low = first;
        let high = first;
        for (let index = first + 1; index < end; index++) {
            if (rows[index].values[metric] < rows[low].values[metric]) low = index;
            if (rows[index].values[metric] > rows[high].values[metric]) high = index;
        }
        points.push(rows[Math.min(low, high)]);
        if (low !== high) points.push(rows[Math.max(low, high)]);
    }
    points.push(rows.at(-1));
    return points;
}

function drawChart(canvas, rows, metric, from, until, formatTime, palette) {
    const width = canvas.clientWidth;
    const height = canvas.clientHeight;
    if (!width || !height) return;
    const pixelRatio = window.devicePixelRatio || 1;
    canvas.width = Math.round(width * pixelRatio);
    canvas.height = Math.round(height * pixelRatio);
    const context = canvas.getContext("2d");
    context.scale(pixelRatio, pixelRatio);
    const labelSize = Number.parseFloat(getComputedStyle(canvas).fontSize);
    const labelScale = labelSize / 11;
    context.font = labelSize + "px " + palette.font;

    const left = Math.round(62 * labelScale);
    const right = width - Math.round(12 * labelScale);
    const top = Math.round(12 * labelScale);
    const bottom = height - Math.round(25 * labelScale);
    if (right <= left) return;
    const points = plotPoints(rows, metric, Math.max(1, Math.floor((right - left) / 2)));
    let min = Infinity;
    let max = -Infinity;
    for (const point of points) {
        min = Math.min(min, point.values[metric]);
        max = Math.max(max, point.values[metric]);
    }
    const padding = Math.max((max - min) * 0.08, Math.abs(max) * 0.0001, 0.01);
    min -= padding;
    max += padding;

    context.fillStyle = palette.muted;
    context.strokeStyle = palette.border;
    context.textBaseline = "middle";
    for (let index = 0; index <= 2; index++) {
        const y = top + index * (bottom - top) / 2;
        context.beginPath();
        context.moveTo(left, y);
        context.lineTo(right, y);
        context.stroke();
        context.fillText(numberLabel.format(max - index * (max - min) / 2), 0, y, left - 5);
    }

    context.textBaseline = "top";
    const firstLabel = formatTime.format(from);
    const middleLabel = formatTime.format(from + (until - from) / 2);
    const lastLabel = formatTime.format(until);
    context.fillText(firstLabel, left, bottom + 6);
    const edgeWidth = Math.max(context.measureText(firstLabel).width, context.measureText(lastLabel).width);
    if (right - left > 2 * edgeWidth + context.measureText(middleLabel).width + 16) {
        context.textAlign = "center";
        context.fillText(middleLabel, (left + right) / 2, bottom + 6);
    }
    context.textAlign = "right";
    context.fillText(lastLabel, right, bottom + 6);

    context.beginPath();
    context.strokeStyle = palette.accent;
    context.fillStyle = palette.accent;
    context.lineWidth = 1.6;
    points.forEach((point, index) => {
        const x = left + (point.time - from) / (until - from) * (right - left);
        const y = top + (max - point.values[metric]) / (max - min) * (bottom - top);
        if (points.length === 1) {
            context.arc(x, y, 2.5, 0, 2 * Math.PI);
            context.fill();
        } else if (index === 0) {
            context.moveTo(x, y);
        } else {
            context.lineTo(x, y);
        }
    });
    context.stroke();
}

function drawCharts() {
    charts.hidden = historyRows.length === 0;
    if (charts.hidden) {
        return;
    }

    const from = historyEnd - historyWindows[currentRange];
    let formatTime = hourLabel;
    if (currentRange === "24h") formatTime = dayHourLabel;
    if (currentRange === "7d") formatTime = dateLabel;
    const styles = getComputedStyle(charts);
    const palette = {
        accent: styles.getPropertyValue("--accent").trim(),
        border: styles.getPropertyValue("--border").trim(),
        muted: styles.getPropertyValue("--muted").trim(),
        font: styles.getPropertyValue("--mono").trim()
    };
    metricIds.forEach((metric, index) => {
        const canvas = document.getElementById(metric + "-chart");
        drawChart(canvas, historyRows, index, from, historyEnd, formatTime, palette);
    });
}

function updateRefreshStatus() {
    refreshHistory.disabled = Boolean(historyRequest);
    refreshStatus.dataset.live = String(currentRange === "15m");
    if (currentRange === "15m") {
        refreshStatus.textContent = "Live";
    } else if (historyRequest) {
        refreshStatus.textContent = "Updating…";
    } else {
        const seconds = Math.max(0, Math.ceil((nextHistoryRefresh - Date.now()) / 1000));
        refreshStatus.textContent = "Next in " + seconds + "s";
    }
}

function scheduleHistoryRefresh(delay) {
    nextHistoryRefresh = Date.now() + delay;
    historyTimer = setTimeout(loadHistory, delay);
}

async function loadHistory() {
    if (historyRequest) {
        return;
    }
    clearTimeout(historyTimer);
    const range = currentRange;
    const readingAtStart = latestReading;
    const controller = new AbortController();
    historyRequest = controller;
    const timeout = setTimeout(() => controller.abort(), 12000);
    updateRefreshStatus();

    if (historyRows.length === 0) {
        historyStatus.textContent = "Loading measurement history…";
    }

    try {
        const response = await fetch("/cgi-bin/measurements?range=" + range, {
            cache: "no-store",
            signal: controller.signal
        });
        if (!response.ok) throw new Error("History unavailable");
        const rows = readCsv(await response.text());
        if (historyRequest !== controller) return;

        // check the newest row before sorting in case the hub clock stepped backwards
        lastHistoryReading = readingAtStart;
        if (rows.at(-1)?.fields.join(",") === latestReading) {
            lastHistoryReading = latestReading;
        }

        rows.sort((first, second) => first.time - second.time);
        const serverEnd = Date.parse(response.headers.get("X-Sensor-Hub-History-End"));
        historyEnd = serverEnd;
        if (!Number.isFinite(historyEnd)) {
            historyEnd = Math.max(Date.now(), rows.at(-1)?.time ?? 0);
        }
        const from = historyEnd - historyWindows[range];
        historyRows = rows.filter(row => row.time >= from && row.time <= historyEnd);
        historyStatus.textContent = historyRows.length ? "" : "No readings in this period.";
        historyFailed = false;
        drawCharts();
    } catch {
        if (historyRequest === controller) {
            historyFailed = true;
            historyStatus.textContent = "History is temporarily unavailable. Retrying…";
        }
    } finally {
        clearTimeout(timeout);
        if (historyRequest === controller) {
            historyRequest = undefined;
            let delay = historyRefreshIntervals[range];
            if (range === "15m" && historyFailed) {
                delay = liveRetryMs;
            }
            // the quiet refresh also catches identical rows written in the same second
            scheduleHistoryRefresh(delay);
            updateRefreshStatus();
        }
    }
}

function selectRange(range) {
    historyRequest?.abort();
    historyRequest = undefined;
    currentRange = range;
    historyRows = [];
    historyFailed = false;

    const url = new URL(window.location.href);
    url.searchParams.set("range", range);
    window.history.replaceState(null, "", url);

    rangeButtons.forEach(button => {
        button.setAttribute("aria-pressed", String(button.dataset.range === range));
    });
    drawCharts();
    loadHistory();
}

rangeButtons.forEach(button => {
    button.addEventListener("click", () => selectRange(button.dataset.range));
});
refreshHistory.addEventListener("click", loadHistory);
new ResizeObserver(drawCharts).observe(charts);
setInterval(updateRefreshStatus, 1000);

const requestedRange = new URL(window.location.href).searchParams.get("range");
if (Object.hasOwn(historyWindows, requestedRange)) {
    selectRange(requestedRange);
} else {
    selectRange(currentRange);
}

async function pollMeasurements() {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), requestTimeoutMs);

    try {
        const response = await fetch("/cgi-bin/measurements?range=latest", {
            cache: "no-store",
            signal: controller.signal
        });
        showNtpStatus(response.headers.get("X-Sensor-Hub-NTP"));

        if (!response.ok) {
            dataStatus.textContent = "Readings are temporarily unavailable. Retrying…";
            await response.text();
        } else {
            showMeasurement(await response.text());
            if (currentRange === "15m" && latestReading !== lastHistoryReading && !historyFailed) {
                loadHistory();
            }
        }
    } catch {
        showNtpStatus(null);
        dataStatus.textContent = "Could not refresh readings. Retrying…";
    } finally {
        clearTimeout(timeout);
        // schedule the next request after this one has finished
        setTimeout(pollMeasurements, pollIntervalMs);
    }
}

pollMeasurements();
