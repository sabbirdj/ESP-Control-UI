/**
 * Macro Keypad Web App
 * Uses WebHID API to communicate with Leonardo Beetle RawHID
 */

// ==================== Constants ====================
const CMD_SET_BTN = 0x01;
const CMD_GET_BTN = 0x02;
const CMD_GET_ALL = 0x03;
const CMD_SAVE = 0x04;
const CMD_TEST_KEY = 0x05;
const CMD_PING = 0x06;
const CMD_SWITCH_PROFILE = 0x07;

const ACTION_NONE = 0x00;
const ACTION_KEY = 0x01;
const ACTION_COMBO = 0x02;
const ACTION_TEXT = 0x03;
const ACTION_MEDIA = 0x04;
const ACTION_VOLUME = 0x05;
const ACTION_SCROLL = 0x06;
const ACTION_ZOOM = 0x07;


const MOD_CTRL = 0x01;
const MOD_SHIFT = 0x02;
const MOD_ALT = 0x04;
const MOD_GUI = 0x08;

const REPORT_SIZE = 64;

// RawHID uses these vendor-defined usage pages
// RawHID uses these vendor-defined usage pages
const RAWHID_USAGE_PAGE = 0xFF00; // Standard for HID-Project
const RAWHID_USAGE = 0x0200;

// ==================== State ====================
let hidDevice = null;
let serialPort = null;
let serialReader = null;
let outputReportId = 0;
let currentProfileId = 0;

// Configs for the CURRENT Profile (We fetch one profile at a time)
let buttonConfigs = Array(6).fill(null).map(() => ({
    actionType: ACTION_NONE,
    modifiers: 0,
    keyCode: 0,
    text: ''
}));
let currentEditButton = 1;

// ==================== Key Name Mapping (HID Usage IDs) ====================
const keyNames = {
    4: 'A', 5: 'B', 6: 'C', 7: 'D', 8: 'E', 9: 'F',
    10: 'G', 11: 'H', 12: 'I', 13: 'J', 14: 'K', 15: 'L',
    16: 'M', 17: 'N', 18: 'O', 19: 'P', 20: 'Q', 21: 'R',
    22: 'S', 23: 'T', 24: 'U', 25: 'V', 26: 'W', 27: 'X',
    28: 'Y', 29: 'Z',
    39: '0', 30: '1', 31: '2', 32: '3', 33: '4',
    34: '5', 35: '6', 36: '7', 37: '8', 38: '9',
    58: 'F1', 59: 'F2', 60: 'F3', 61: 'F4', 62: 'F5', 63: 'F6',
    64: 'F7', 65: 'F8', 66: 'F9', 67: 'F10', 68: 'F11', 69: 'F12',
    40: 'Enter', 41: 'Escape', 42: 'Backspace', 43: 'Tab', 44: 'Space',
    82: '↑', 81: '↓', 80: '←', 79: '→',
    76: 'Delete', 74: 'Home', 77: 'End', 75: 'PgUp', 78: 'PgDn'
};

// ==================== Initialization ====================
document.addEventListener('DOMContentLoaded', () => {
    document.getElementById('connectBtn').addEventListener('click', connectDevice);
    document.getElementById('disconnectBtn').addEventListener('click', disconnectDevice);

    // Initialize Selects
    // Initialize Selects
    const keySelect = document.getElementById('keySelect');
    const comboKeySelect = document.getElementById('comboKeySelect');
    // New Selects
    const mediaSelect = document.getElementById('mediaSelect');
    const volumeSelect = document.getElementById('volumeSelect');
    const scrollSelect = document.getElementById('scrollSelect');


    comboKeySelect.innerHTML = keySelect.innerHTML;

    // Initialize Profile Tabs
    document.querySelectorAll('.tab').forEach(tab => {
        tab.addEventListener('click', (e) => {
            const pid = parseInt(e.target.dataset.profile);
            switchProfile(pid);
        });
    });

    // Check Support
    if (!('hid' in navigator) && !('serial' in navigator)) {
        showToast('Your browser supports neither WebHID nor Web Serial.', 'error');
        document.getElementById('connectBtn').disabled = true;
    } else if (!('hid' in navigator)) {
        console.log('WebHID not supported, defaulting to Web Serial.');
    }
});

// ==================== WebHID Connection ====================
// ==================== Connection Logic ====================
async function connectDevice() {
    // Priority: HID -> Serial
    // If HID is supported, try it. If it fails or user cancels, maybe try Serial?
    // Use a simple heuristic: If HID is supported, prefer it. If not, force Serial.

    if ('hid' in navigator) {
        try {
            await connectHID();
        } catch (e) {
            console.log('HID Connection cancelled or failed', e);
            // Optional: Ask user if they want to try Serial? 
            // For now, let's keep them separate or just fail.
            // Actually, let's look for Serial if HID failed? No, explicit is better.
            if (confirm("HID Connection failed. Try Web Serial (Android compatibility)?")) {
                await connectSerial();
            }
        }
    } else if ('serial' in navigator) {
        await connectSerial();
    }
}

async function connectHID() {
    const devices = await navigator.hid.requestDevice({
        filters: [
            { vendorId: 0x2341, productId: 0x8036 }, // Leonardo Beetle
            { vendorId: 0x2341, productId: 0x8037 },
            { vendorId: 0x2341 },
            { usagePage: RAWHID_USAGE_PAGE }
        ]
    });

    if (devices.length === 0) return;

    hidDevice = devices[0];
    if (!hidDevice.opened) await hidDevice.open();

    // Find RawHID Interface
    let foundRawHID = false;
    for (const collection of hidDevice.collections) {
        if (collection.usagePage === 0xFF00) {
            outputReportId = collection.outputReports?.[0]?.reportId || 0;
            foundRawHID = true;
            break;
        }
    }
    if (!foundRawHID) outputReportId = 0;

    hidDevice.addEventListener('inputreport', handleInputReport);
    updateConnectionStatus(true);
    showToast('Device connected (HID)!', 'success');

    setTimeout(initDevice, 1000);
}

async function connectSerial() {
    try {
        const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x2341 }] });
        await port.open({ baudRate: 115200 });

        serialPort = port;
        readSerialLoop(); // Start reading

        updateConnectionStatus(true);
        showToast('Device connected (Serial)!', 'success');
        setTimeout(initDevice, 1000);

    } catch (e) {
        showToast('Serial Connection failed: ' + e.message, 'error');
    }
}

async function initDevice() {
    log('Sending PING...');
    await sendReport([CMD_PING]);
    setTimeout(() => switchProfile(0), 500);
}

async function readSerialLoop() {
    while (serialPort && serialPort.readable) {
        const reader = serialPort.readable.getReader();
        serialReader = reader;
        try {
            while (true) {
                const { value, done } = await reader.read();
                if (done) break;
                if (value) {
                    // Serial data stream is unstructured. 
                    // We need to parse 64-byte chunks or identify commands.
                    // IMPORTANT: The device sends 64-byte responses. 
                    // But we might receive partial chunks.
                    // Improved logic: Buffer data until we have 64 bytes.
                    handleSerialData(value);
                }
            }
        } catch (e) {
            console.error(e);
        } finally {
            reader.releaseLock();
        }
    }
}

let serialBuffer = new Uint8Array(0);
function handleSerialData(chunk) {
    // Append chunk to buffer
    const newBuffer = new Uint8Array(serialBuffer.length + chunk.length);
    newBuffer.set(serialBuffer);
    newBuffer.set(chunk, serialBuffer.length);
    serialBuffer = newBuffer;

    // Process while we have at least 64 bytes
    while (serialBuffer.length >= 64) {
        const packet = serialBuffer.slice(0, 64);
        serialBuffer = serialBuffer.slice(64);
        handleInputReport({ data: { buffer: packet.buffer } }); // Stub event to reuse handler
    }
}

async function disconnectDevice() {
    if (hidDevice) {
        hidDevice.removeEventListener('inputreport', handleInputReport);
        await hidDevice.close();
        hidDevice = null;
    }
    if (serialPort) {
        if (serialReader) await serialReader.cancel();
        await serialPort.close();
        serialPort = null;
    }
    updateConnectionStatus(false);
    showToast('Device disconnected', 'success');
}

// ==================== HID/Serial Communication ====================
async function sendReport(data) {
    const report = new Uint8Array(REPORT_SIZE);
    report.fill(0);
    for (let i = 0; i < data.length && i < REPORT_SIZE; i++) {
        report[i] = typeof data[i] === 'number' ? data[i] : 0;
    }

    // WEB SERIAL SEND
    if (serialPort && serialPort.writable) {
        const writer = serialPort.writable.getWriter();
        await writer.write(report);
        writer.releaseLock();
        return true;
    }

    // HID SEND
    if (hidDevice && hidDevice.opened) {
        try {
            await hidDevice.sendReport(outputReportId, report);
            return true;
        } catch (error) {
            log(`SendReport(Cmd ${data[0]}) Failed: ${error.message}`);
            try {
                await hidDevice.sendFeatureReport(0, report);
                return true;
            } catch (featureError) {
                log(`Feature Failed: ${featureError.message}`);
                return false;
            }
        }
    }
    return false;
}

function handleInputReport(event) {
    const data = new Uint8Array(event.data.buffer);
    const cmd = data[0];

    // log(`Received Input: 0x${cmd.toString(16)}`);

    switch (cmd) {
        case CMD_PING:
            if (data[1] === 0x01) showToast('Device Ready', 'success');
            break;
        case CMD_SWITCH_PROFILE:
            // Confirmed switch
            const pid = data[1];
            updateProfileTabs(pid);
            log(`Switched to Profile ${pid}`);
            break;
        case CMD_SET_BTN:
            if (data[1] === 0x01) log('Button Set!');
            break;
        case CMD_GET_BTN:
        case CMD_GET_ALL:
            // New Protocol: [CMD, BUTTON_ID, TOTAL, TYPE, MOD, KEY, TEXT..., PROFILE_ID]
            // Wait, handleRawHID sends:
            // CMD_GET_ALL: response[1]=id, [2]=total, [3]=type, [4]=mod, [5]=key, [6]=text, [63]=profileId

            const btnId = cmd === CMD_GET_ALL ? data[1] : data[2];
            const pId = data[63]; // Check if coming from right profile

            // Only update if it matches our expected profile or force valid
            if (btnId >= 1 && btnId <= 6) {
                const idx = btnId - 1;
                buttonConfigs[idx] = {
                    actionType: data[3],
                    modifiers: data[4],
                    // Combine 2 bytes for 16-bit KeyCode
                    keyCode: data[5] | (data[6] << 8),
                    // Text starts at index 7 now
                    text: new TextDecoder().decode(data.slice(7, 39)).replace(/\0/g, '')
                };
                updateButtonDisplay(btnId);
                // log(`Button ${btnId} Config Updated`);
            }
            break;
        case CMD_SAVE:
            if (data[1] === 0x01) showToast('EEPROM Saved', 'success');
            break;
    }
}

// ==================== Device Commands ====================
async function switchProfile(pid) {
    currentProfileId = pid;
    updateProfileTabs(pid);

    // 1. Tell Device to Switch (so it knows what buttons to press)
    await sendReport([CMD_SWITCH_PROFILE, pid]);

    // 2. Fetch config for this profile
    setTimeout(() => refreshAll(), 100);
}

function updateProfileTabs(pid) {
    document.querySelectorAll('.tab').forEach(t => t.classList.remove('active'));
    const tab = document.querySelector(`.tab[data-profile="${pid}"]`);
    if (tab) tab.classList.add('active');
}

async function refreshAll() {
    if (!hidDevice) return;
    // Protocol: [CMD_GET_ALL, PROFILE_ID]
    await sendReport([CMD_GET_ALL, currentProfileId]);
}

async function saveToDevice() {
    await sendReport([CMD_SAVE]);
}

async function setButtonConfig(btnId, config) {
    // Protocol: [CMD_SET_BTN, PROFILE_ID, BTN_ID, TYPE, MOD, KEY, TEXT...]
    const data = new Uint8Array(REPORT_SIZE);
    data[0] = CMD_SET_BTN;
    data[1] = currentProfileId;
    data[2] = btnId;
    data[3] = config.actionType;
    data[4] = config.modifiers;
    // Split 16-bit KeyCode into 2 bytes
    data[5] = config.keyCode & 0xFF;
    data[6] = (config.keyCode >> 8) & 0xFF;

    const textBytes = new TextEncoder().encode(config.text);
    // Text starts at index 7
    for (let i = 0; i < textBytes.length && i < 31; i++) {
        data[7 + i] = textBytes[i];
    }
    await sendReport(data);
}

async function testAction() {
    // Basic test
    await sendReport([CMD_TEST_KEY, 0, 65]);
}

// Function removed as per user request

// ==================== UI ====================
function editButton(btnId) { currentEditButton = btnId; renderEditModal(btnId); }
function renderEditModal(btnId) {
    const config = buttonConfigs[btnId - 1];
    document.getElementById('editBtnId').textContent = btnId;
    document.getElementById('actionType').value = config.actionType;

    // Defaults
    document.getElementById('keySelect').value = config.keyCode || 49;
    document.getElementById('comboKeySelect').value = config.keyCode || 49;
    document.getElementById('mediaSelect').value = config.keyCode || 0xCD;
    document.getElementById('volumeSelect').value = config.keyCode || 0xE9;
    document.getElementById('scrollSelect').value = config.keyCode || 0;


    document.getElementById('modCtrl').checked = (config.modifiers & MOD_CTRL) !== 0;
    document.getElementById('modShift').checked = (config.modifiers & MOD_SHIFT) !== 0;
    document.getElementById('modAlt').checked = (config.modifiers & MOD_ALT) !== 0;
    document.getElementById('modGui').checked = (config.modifiers & MOD_GUI) !== 0;
    document.getElementById('textInput').value = config.text;

    updateActionFields();
    document.getElementById('editModal').classList.add('active');
}
function closeModal() { document.getElementById('editModal').classList.remove('active'); }

function updateActionFields() {
    const actionType = parseInt(document.getElementById('actionType').value);

    const hideAll = () => {
        ['keyFields', 'comboFields', 'textFields', 'mediaFields', 'volumeFields', 'scrollFields'].forEach(id => {
            document.getElementById(id).classList.add('hidden');
        });
    }
    hideAll();

    if (actionType === ACTION_KEY) document.getElementById('keyFields').classList.remove('hidden');
    else if (actionType === ACTION_COMBO) document.getElementById('comboFields').classList.remove('hidden');
    else if (actionType === ACTION_TEXT) document.getElementById('textFields').classList.remove('hidden');
    else if (actionType === ACTION_MEDIA) document.getElementById('mediaFields').classList.remove('hidden');
    else if (actionType === ACTION_VOLUME) document.getElementById('volumeFields').classList.remove('hidden');
    else if (actionType === ACTION_SCROLL || actionType === ACTION_ZOOM) document.getElementById('scrollFields').classList.remove('hidden');

}

async function applyButtonConfig() {
    const actionType = parseInt(document.getElementById('actionType').value);
    let modifiers = 0; let keyCode = 0; let text = '';

    if (actionType === ACTION_KEY) keyCode = parseInt(document.getElementById('keySelect').value);
    else if (actionType === ACTION_COMBO) {
        if (document.getElementById('modCtrl').checked) modifiers |= MOD_CTRL;
        if (document.getElementById('modShift').checked) modifiers |= MOD_SHIFT;
        if (document.getElementById('modAlt').checked) modifiers |= MOD_ALT;
        if (document.getElementById('modGui').checked) modifiers |= MOD_GUI;
        keyCode = parseInt(document.getElementById('comboKeySelect').value);
    }
    else if (actionType === ACTION_TEXT) text = document.getElementById('textInput').value;
    else if (actionType === ACTION_MEDIA) keyCode = parseInt(document.getElementById('mediaSelect').value);
    else if (actionType === ACTION_VOLUME) keyCode = parseInt(document.getElementById('volumeSelect').value);
    else if (actionType === ACTION_SCROLL || actionType === ACTION_ZOOM) keyCode = parseInt(document.getElementById('scrollSelect').value);


    const config = { actionType, modifiers, keyCode, text };
    buttonConfigs[currentEditButton - 1] = config;
    await setButtonConfig(currentEditButton, config);
    updateButtonDisplay(currentEditButton);
    closeModal();
    showToast(`Button ${currentEditButton} Updated!`);
}

function updateButtonDisplay(btnId) {
    const config = buttonConfigs[btnId - 1];
    const el = document.getElementById(`btn${btnId}Action`);
    let t = 'Not configured';

    if (config.actionType === ACTION_KEY) t = keyNames[config.keyCode] || 'Key ' + config.keyCode;
    else if (config.actionType === ACTION_COMBO) t = 'Combo';
    else if (config.actionType === ACTION_TEXT) t = 'Text';
    else if (config.actionType === ACTION_MEDIA) {
        const m = document.querySelector(`#mediaSelect option[value="${config.keyCode}"]`);
        t = m ? m.text : 'Media';
    }
    else if (config.actionType === ACTION_VOLUME) {
        const v = document.querySelector(`#volumeSelect option[value="${config.keyCode}"]`);
        t = v ? v.text : 'Volume';
    }
    else if (config.actionType === ACTION_SCROLL) {
        t = config.keyCode === 0 ? 'Scroll Up' : 'Scroll Down';
    }
    else if (config.actionType === ACTION_ZOOM) {
        t = config.keyCode === 0 ? 'Zoom In' : 'Zoom Out';
    }


    el.textContent = t;
}
function showToast(msg, type = 'success') {
    const t = document.getElementById('toast');
    t.textContent = msg;
    t.className = 'toast ' + type;
    setTimeout(() => t.classList.add('show'), 10);
    setTimeout(() => t.classList.remove('show'), 3000);
}
function updateConnectionStatus(connected) {
    const dot = document.getElementById('statusIndicator');
    const text = document.getElementById('statusText');
    const connectBtn = document.getElementById('connectBtn');
    const disconnectBtn = document.getElementById('disconnectBtn');

    if (connected) {
        dot.className = 'status-dot connected';
        text.textContent = 'Connected';
        connectBtn.disabled = true;
        disconnectBtn.disabled = false;
    } else {
        dot.className = 'status-dot disconnected';
        text.textContent = 'Disconnected';
        connectBtn.disabled = false;
        disconnectBtn.disabled = true;
    }
}
function log(msg) {
    console.log(msg);
}
