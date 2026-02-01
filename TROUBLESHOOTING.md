# Troubleshooting: "Failed to write the report"

## Quick Fix

1. **Unplug** the Leonardo Beetle from USB
2. **Wait 5 seconds**
3. **Plug it back in**
4. **Refresh** the Web App (Ctrl+F5)
5. **Connect** again

## Why This Happens

Windows holds onto the old USB driver state after uploading new firmware. The device reports itself with a new configuration, but Windows still thinks it's using the old setup.

## If Quick Fix Doesn't Work

### Option 1: Different USB Port
- Try plugging into a **different physical USB port**
- This forces Windows to re-enumerate the device

### Option 2: Verify Device in Device Manager
1. Open **Device Manager** (Win+X → Device Manager)
2. Look under **Ports (COM & LPT)** or **Human Interface Devices**
3. Find "Arduino Leonardo" or "USB HID Device"
4. Right-click → **Uninstall Device** → Check "Delete driver"
5. Unplug and replug

### Option 3: Check Chrome Permissions
1. In Chrome, go to: `chrome://settings/content/usbDevices`
2. Remove any old "Arduino Leonardo" entries
3. Refresh and reconnect

## Still Not Working?

The firmware and Web App are using **Usage Page 0xFF00**.

If your Leonardo Beetle is using a different HID-Project version, you may need to change line 34 in `app.js`:

```javascript
const RAWHID_USAGE_PAGE = 0xFF00; // Try 0xFFC0 if this doesn't work
```

Then also change line 126:
```javascript
if (collection.usagePage === 0xFF00) { // Match above
```
