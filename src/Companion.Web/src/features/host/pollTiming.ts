export function pollDelay(failures: number): number {
    return failures <= 0
        ? 2500
        : Math.min(30000, 5000 * 2 ** Math.min(failures - 1, 3));
}
