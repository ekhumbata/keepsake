export const API_HEADERS = {
  'Content-Type': 'application/json',
  Accept: 'application/json',
};

// Matches the firmware's own limit (wifi_service.cpp rejects ssid/password >= 65 chars).
export const WIFI_CREDENTIAL_MAX_LENGTH = 64;

export const STATUS_POLL_INTERVAL_MS = 2000;
export const STATUS_POLL_ATTEMPTS = 8;
export const CLOCK_SYNC_POLL_INTERVAL_MS = 2000;
export const CLOCK_SYNC_POLL_ATTEMPTS = 8;
export const TIME_RUNTIME_POLL_INTERVAL_MS = 3000;
export const NETWORK_SCAN_POLL_INTERVAL_MS = 750;
export const NETWORK_SCAN_POLL_ATTEMPTS = 20;
export const SETTINGS_API_ROOT = '/api/settings';
export const TIME_SETTINGS_API = `${SETTINGS_API_ROOT}/time`;
export const TIME_RUNTIME_API = '/api/runtime/time';
