/* global AudioWorkletProcessor, registerProcessor, sampleRate */
class PcmCapture extends AudioWorkletProcessor {
    constructor() {
        super();
        this.buffer = new Float32Array(2048);
        this.used = 0;
        this.total = 0;
        this.done = false;
        this.port.onmessage = (event) => {
            if (event.data === "finish") this.finish();
        };
    }

    flush() {
        if (!this.used) return;
        const chunk = this.buffer.slice(0, this.used);
        this.port.postMessage({ chunk }, [chunk.buffer]);
        this.used = 0;
    }

    finish() {
        if (this.done) return;
        this.done = true;
        this.flush();
        this.port.postMessage({ done: true });
    }

    process(inputs) {
        if (this.done) return false;
        const samples = inputs[0]?.[0];
        if (!samples) return true;
        for (const sample of samples) {
            this.buffer[this.used++] = sample;
            this.total++;
            if (this.used === this.buffer.length) this.flush();
            if (this.total >= sampleRate * 15) {
                this.finish();
                return false;
            }
        }
        return true;
    }
}

registerProcessor("companion-pcm-capture", PcmCapture);
