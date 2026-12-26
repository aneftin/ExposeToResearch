#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/** Example of uasage:
 * 
 */

/* Full name of the system from the two-letter prefix */
static const char *system_name(const char *talker)
{
	if (!strcmp(talker, "GP"))
		return "GPS (USA)";
	if (!strcmp(talker, "GL"))
		return "GLONASS (Russia)";
	if (!strcmp(talker, "GA"))
		return "Galileo (EU)";
	if (!strcmp(talker, "GB") || !strcmp(talker, "BD"))
		return "BeiDou (China)";
	return "Unknown";
}

/* Signal strength in words; the limits are a rough guide */
static const char *strength(const char *snr)
{
	int level = atoi(snr);

	if (!*snr)
		return "not received";
	if (level >= 35)
		return "strong";
	if (level >= 20)
		return "medium";
	return "weak";
}

/* Print each satellite in one GSV sentence */
static void show(char *line)
{
	char *field, *rest = line;
	char talker[3] = "", id[8] = "";
	int n = 0;

	if (line[0] != '$' || strlen(line) < 6 || strncmp(line + 3, "GSV,", 4))
		return;
	memcpy(talker, line + 1, 2);
	line[strcspn(line, "*")] = '\0';

	/* from field 4: id, elevation, azimuth, signal */
	while ((field = strsep(&rest, ",")) != NULL) {
		if (n >= 4 && (n - 4) % 4 == 0)
			snprintf(id, sizeof(id), "%s", field);
		else if (n >= 4 && (n - 4) % 4 == 3)
			printf("%-17s satellite %-3s signal %2s dB-Hz  %s\n",
			       system_name(talker), id,
			       *field ? field : "-", strength(field));
		n++;
	}
}

/* Every 3 seconds clear the screen and show one full set of satellites */
static void refresh(char *line)
{
	static time_t last;
	static int showing;

	/* RMC starts each new set of sentences */
	if (line[0] == '$' && strstr(line, "RMC,")) {
		showing = time(NULL) - last >= 3;
		if (showing) {
			last = time(NULL);
			printf("\033[2J\033[H");
		}
	}
	if (showing)
		show(line);
}

int main(void)
{

	printf("Please, press power on for 3 seconds and connect the GPS antenna\n");
	printf("SIM868 Logic Analog scanning space...\n");
	struct termios tio;
	char line[128], c;
	size_t len = 0;
	int fd = open("/dev/ttyUSB0", O_RDWR | O_NOCTTY);

	if (fd < 0 || tcgetattr(fd, &tio)) {
		perror("/dev/ttyUSB0");
		return 1;
	}

	cfmakeraw(&tio);
	cfsetspeed(&tio, B115200);
	tcsetattr(fd, TCSANOW, &tio);

	/* SIM868 only: GNSS on, then stream NMEA */
	dprintf(fd, "AT+CGNSPWR=1\r");
	sleep(3);
	dprintf(fd, "AT+CGNSTST=1\r");

	while (read(fd, &c, 1) == 1) {
		if (c == '\n' || c == '\r') {
			line[len] = '\0';
			refresh(line);
			fflush(stdout);
			len = 0;
		} else if (len < sizeof(line) - 1) {
			line[len++] = c;
		}
	}

	close(fd);

	return 0;
}
