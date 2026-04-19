/*
 * uart_termios_demo.c
 *
 * Linux UART demonstration using the termios API.
 *
 * This program:
 * 1. Opens a UART device (example: /dev/ttyUSB0 or /dev/ttyS0)
 * 2. Configures baud rate, data bits, parity, and stop bits
 * 3. Sends a test message
 * 4. Waits for incoming data using select() with a timeout
 * 5. Reads and prints received data
 * 6. Handles common errors cleanly
 *
 * Build:
 *   gcc -Wall -Wextra -o uart_termios_demo uart_termios_demo.c
 *
 * Run:
 *   ./uart_termios_demo /dev/ttyUSB0 115200
 */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

#define BUFFER_SIZE 256
#define DEFAULT_TIMEOUT_SEC 5

/*
 * Convert integer baud rate to termios baud rate constant.
 */
static speed_t get_baud_constant(int baud_rate)
{
    switch (baud_rate) {
        case 9600:
            return B9600;
        case 19200:
            return B19200;
        case 38400:
            return B38400;
        case 57600:
            return B57600;
        case 115200:
            return B115200;
        default:
            return 0;
    }
}

/*
 * Configure UART settings using termios.
 *
 * Demonstrates:
 * - baud rate configuration
 * - 8 data bits
 * - no parity
 * - 1 stop bit
 * - raw mode communication
 */
static int configure_uart(int fd, int baud_rate)
{
    struct termios tty;
    speed_t speed;

    if (tcgetattr(fd, &tty) != 0) {
        perror("tcgetattr failed");
        return -1;
    }

    speed = get_baud_constant(baud_rate);
    if (speed == 0) {
        fprintf(stderr, "Unsupported baud rate: %d\n", baud_rate);
        return -1;
    }

    /*
     * Set input and output baud rates.
     */
    if (cfsetispeed(&tty, speed) != 0 || cfsetospeed(&tty, speed) != 0) {
        perror("cfsetispeed/cfsetospeed failed");
        return -1;
    }

    /*
     * c_cflag settings:
     * - CS8: 8 data bits
     * - no parity
     * - 1 stop bit
     * - no hardware flow control
     * - enable receiver
     * - ignore modem control lines
     */
    tty.c_cflag &= ~PARENB;      /* No parity */
    tty.c_cflag &= ~CSTOPB;      /* 1 stop bit */
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;          /* 8 data bits */
    tty.c_cflag &= ~CRTSCTS;     /* No RTS/CTS flow control */
    tty.c_cflag |= CREAD | CLOCAL;

    /*
     * Raw input mode:
     * disable canonical mode, echo, signals
     */
    tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);

    /*
     * Raw input processing:
     * disable software flow control and special handling
     */
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);
    tty.c_iflag &= ~(INLCR | ICRNL | IGNCR);

    /*
     * Raw output mode:
     * disable output processing
     */
    tty.c_oflag &= ~OPOST;

    /*
     * Read behavior:
     * VMIN = 0, VTIME = 0
     * select() will handle timeout, so reads can be non-blocking in behavior.
     */
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        perror("tcsetattr failed");
        return -1;
    }

    return 0;
}

/*
 * Send a test message to the UART device.
 */
static int transmit_message(int fd, const char *message)
{
    ssize_t bytes_written = write(fd, message, strlen(message));
    if (bytes_written < 0) {
        perror("write failed");
        return -1;
    }

    if (tcdrain(fd) != 0) {
        perror("tcdrain failed");
        return -1;
    }

    printf("Transmitted %zd bytes: %s", bytes_written, message);
    return 0;
}

/*
 * Wait for incoming data using select() with timeout,
 * then read and print the received bytes.
 *
 * This demonstrates timeout-based UART reception.
 */
static int receive_with_timeout(int fd, int timeout_sec)
{
    fd_set read_fds;
    struct timeval timeout;
    char buffer[BUFFER_SIZE];
    int ready;
    ssize_t bytes_read;

    FD_ZERO(&read_fds);
    FD_SET(fd, &read_fds);

    timeout.tv_sec = timeout_sec;
    timeout.tv_usec = 0;

    printf("Waiting up to %d seconds for incoming data...\n", timeout_sec);

    ready = select(fd + 1, &read_fds, NULL, NULL, &timeout);
    if (ready < 0) {
        perror("select failed");
        return -1;
    }

    if (ready == 0) {
        printf("No data received within timeout period.\n");
        return 0;
    }

    if (!FD_ISSET(fd, &read_fds)) {
        printf("select returned, but UART fd was not set.\n");
        return -1;
    }

    bytes_read = read(fd, buffer, sizeof(buffer) - 1);
    if (bytes_read < 0) {
        perror("read failed");
        return -1;
    }

    if (bytes_read == 0) {
        printf("No bytes were read from the UART device.\n");
        return 0;
    }

    buffer[bytes_read] = '\0';
    printf("Received %zd bytes: %s\n", bytes_read, buffer);

    return 0;
}

int main(int argc, char *argv[])
{
    const char *device_path;
    int baud_rate = 115200;
    int fd;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s <uart_device> [baud_rate]\n", argv[0]);
        fprintf(stderr, "Example: %s /dev/ttyUSB0 115200\n", argv[0]);
        return EXIT_FAILURE;
    }

    device_path = argv[1];

    if (argc == 3) {
        baud_rate = atoi(argv[2]);
        if (baud_rate <= 0) {
            fprintf(stderr, "Invalid baud rate: %s\n", argv[2]);
            return EXIT_FAILURE;
        }
    }

    /*
     * Open UART device.
     *
     * O_RDWR   : open for reading and writing
     * O_NOCTTY : do not make this device the controlling terminal
     */
    fd = open(device_path, O_RDWR | O_NOCTTY);
    if (fd < 0) {
        fprintf(stderr, "Failed to open device %s: %s\n",
                device_path, strerror(errno));

        if (errno == EACCES) {
            fprintf(stderr, "Permission denied. Check UART device permissions.\n");
        } else if (errno == ENOENT) {
            fprintf(stderr, "Invalid device path. UART device does not exist.\n");
        }

        return EXIT_FAILURE;
    }

    printf("Opened UART device: %s\n", device_path);

    if (configure_uart(fd, baud_rate) != 0) {
        close(fd);
        return EXIT_FAILURE;
    }

    printf("Configured UART: %d baud, 8 data bits, no parity, 1 stop bit\n",
           baud_rate);

    if (transmit_message(fd, "Hello from UART termios demo!\n") != 0) {
        close(fd);
        return EXIT_FAILURE;
    }

    if (receive_with_timeout(fd, DEFAULT_TIMEOUT_SEC) != 0) {
        close(fd);
        return EXIT_FAILURE;
    }

    if (close(fd) != 0) {
        perror("close failed");
        return EXIT_FAILURE;
    }

    printf("UART demo completed successfully.\n");
    return EXIT_SUCCESS;
}
