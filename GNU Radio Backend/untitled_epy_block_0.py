import numpy as np
from gnuradio import gr
import serial


class blk(gr.sync_block):
    def __init__(self, freq_mhz=866.5, att_db=0):
        gr.sync_block.__init__(self, name='BeeSDR',
                               in_sig=[np.complex64], out_sig=None)
        self.port = 'COM3'
        self.ser = None
        self.freq_mhz = freq_mhz      # attribute names must match the argument names
        self.att_db = att_db
        self._sent_freq = None
        self._sent_att = None

    def start(self):
        self.ser = serial.Serial(self.port)
        self.ser.reset_output_buffer()
        self._sent_freq = None        # force a send after (re)start
        self._sent_att = None
        return True

    def work(self, input_items, output_items):
        x = input_items[0]

        # command frames go out only when a value changed, always before the sample buffer
        f = self.freq_mhz
        if f != self._sent_freq:
            w = int(round(f * 10))                                   # 0.1 MHz steps
            self.ser.write(bytes([0x80, 0x80, (w >> 8) & 0xFF, w & 0xFF]))
            self._sent_freq = f

        a = int(self.att_db)
        if a != self._sent_att:
            self.ser.write(bytes([0xF0, 0xF0, 0x00, a & 0xFF]))
            self._sent_att = a

        i7 = np.rint(64 + 63 * np.clip(x.real, -1, 1)).astype(np.uint8)   # 0..127
        q7 = np.rint(64 + 63 * np.clip(x.imag, -1, 1)).astype(np.uint8)   # 0..127
        buf = np.empty(2 * len(x), np.uint8)
        buf[0::2] = i7            # I: MSB = 0
        buf[1::2] = q7 | 0x80     # Q: MSB = 1
        self.ser.write(buf.tobytes())
        return len(x)

    def stop(self):
        if self.ser:
            self.ser.close()
            self.ser = None
        return True