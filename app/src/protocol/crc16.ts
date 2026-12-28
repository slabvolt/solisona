/**
 * CRC-16/CCITT-FALSE as specified in docs/ble-gatt-spec.md:
 * polynomial 0x1021, initial value 0xFFFF, no reflection, no final XOR.
 * Check value for ASCII "123456789" is 0x29B1.
 * CRC fields are stored little-endian and cover all preceding bytes.
 */
export function crc16CcittFalse(data: Uint8Array, start = 0, end = data.length): number {
  let crc = 0xffff;
  for (let i = start; i < end; i++) {
    crc ^= data[i] << 8;
    for (let bit = 0; bit < 8; bit++) {
      crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xffff : (crc << 1) & 0xffff;
    }
  }
  return crc & 0xffff;
}

/** Append the CRC of `body` as two little-endian bytes. */
export function appendCrc(body: Uint8Array): Uint8Array {
  const out = new Uint8Array(body.length + 2);
  out.set(body, 0);
  const crc = crc16CcittFalse(body);
  out[body.length] = crc & 0xff;
  out[body.length + 1] = (crc >> 8) & 0xff;
  return out;
}

export class CrcError extends Error {
  constructor(message = "CRC-16 mismatch") {
    super(message);
    this.name = "CrcError";
  }
}

/** Verify the trailing little-endian CRC of a characteristic value. */
export function verifyCrc(value: Uint8Array): boolean {
  if (value.length < 3) return false;
  const stored = value[value.length - 2] | (value[value.length - 1] << 8);
  return stored === crc16CcittFalse(value, 0, value.length - 2);
}

export function assertCrc(value: Uint8Array): void {
  if (!verifyCrc(value)) throw new CrcError();
}

export function toHex(bytes: Uint8Array, sep = " "): string {
  return Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join(sep);
}
