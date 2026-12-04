"use strict";

const pollIntervalMs = 2000;
const requestTimeoutMs = 5000;
const ntpStatus = document.getElementById("ntp-status");
const dataStatus = document.getElementById("data-status");
const measurement = document.getElementById("measurement");

function showNtpStatus(status) {
    switch (status) {
        case "synchronized":
            ntpStatus.textContent = "Годинник синхронізовано через NTP.";
            break;
        case "timeout":
            ntpStatus.textContent = "NTP не відповів вчасно. Хаб вимірює за системним часом, який може бути неточним.";
            break;
        case "pending":
            ntpStatus.textContent = "Синхронізація NTP ще не підтверджена.";
            break;
        default:
            ntpStatus.textContent = "Стан синхронізації NTP недоступний.";
    }
}

function showMeasurement(csv) {
    const lines = csv.trimEnd().split("\n");

    if (lines.length === 1) {
        measurement.hidden = true;
        dataStatus.textContent = "Вимірювань ще немає.";
        return;
    }

    const fields = lines[1].trim().split(",");
    if (fields.length !== 5) {
        throw new Error("Invalid measurement CSV");
    }

    const [timestamp, illuminance, temperature, pressure, humidity] = fields;
    document.getElementById("timestamp").textContent = timestamp;
    document.getElementById("illuminance").textContent = illuminance + " лк";
    document.getElementById("temperature").textContent = temperature + " °C";
    document.getElementById("pressure").textContent = pressure + " гПа";
    document.getElementById("humidity").textContent = humidity + " %";
    measurement.hidden = false;
    dataStatus.textContent = "Останнє записане вимірювання";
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
            dataStatus.textContent = "Дані тимчасово недоступні. Спробуємо ще раз.";
            await response.text();
        } else {
            showMeasurement(await response.text());
        }
    } catch {
        showNtpStatus(null);
        dataStatus.textContent = "Не вдалося оновити дані. Спробуємо ще раз.";
    } finally {
        clearTimeout(timeout);
        // schedule the next request after this one has finished
        setTimeout(pollMeasurements, pollIntervalMs);
    }
}

pollMeasurements();
