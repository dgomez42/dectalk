/*
 * canada_norm.c - Canadian text normalization for the Canadian DECtalk (built with -DCANADA).
 *
 * Runs on the text given to TextToSpeechSpeak before the engine sees it. Text inside [...] (commands,
 * phonemes) is passed through untouched. Rewrites:
 *   ISO dates        2026-11-18          -> November 18, 2026
 *   postal codes     K1A 0B1             -> K 1 eh, 0 B 1     (letters read as letters, A as 'eh', Z is zed)
 *   provinces        ", ON" ", QC" ...   -> , Ontario / , Quebec ...  (after a comma)
 *   highways         Hwy 401 / Hwy. 7    -> Highway 4 oh 1 / Highway 7
 *   metric can_units     5 km, 100 km/h, 2 L, 500 mL, 3 kg, 20 cm, 101 kPa, 5 ha, -5 °C ...
 *                                        -> 5 kilometres, 100 kilometres per hour, ... minus 5 degrees Celsius
 *   money            C$5.25 / 5.25 CAD   -> $5.25 Canadian
 *   Ste.             Sault Ste. Marie    -> Sault Saint Marie
 * The input is cp1252 (DT Pad sends ANSI text).
 */
#include <stdlib.h>
#include <string.h>

typedef struct { char *p; size_t n, cap; } obuf;

static void oput(obuf *o, const char *s, size_t n)
{
	if (o->n + n + 1 > o->cap)
	{
		size_t c = (o->cap ? o->cap * 2 : 256);
		char *q;
		while (c < o->n + n + 1) c *= 2;
		q = (char *)realloc(o->p, c);
		if (!q) return;
		o->p = q; o->cap = c;
	}
	memcpy(o->p + o->n, s, n);
	o->n += n;
	o->p[o->n] = 0;
}
static void ostr(obuf *o, const char *s) { oput(o, s, strlen(s)); }

static int isdig(int c) { return c >= '0' && c <= '9'; }
static int isup(int c) { return c >= 'A' && c <= 'Z'; }
static int islet(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || ((unsigned char)c >= 0xC0); }
static int isaln(int c) { return isdig(c) || islet(c); }
static int in_set(const char *s, int c) { for (; *s; s++) if (*s == c) return 1; return 0; }

static const char *can_months[] = { "January", "February", "March", "April", "May", "June", "July",
	"August", "September", "October", "November", "December" };

static const struct { const char *code, *name; } can_prov[] = {
	{ "ON", "Ontario" }, { "QC", "Quebec" }, { "BC", "British Columbia" }, { "AB", "Alberta" },
	{ "SK", "Saskatchewan" }, { "MB", "Manitoba" }, { "NS", "Nova Scotia" }, { "NB", "New Brunswick" },
	{ "NL", "Newfoundland and Labrador" }, { "PE", "Prince Edward Island" }, { "PEI", "Prince Edward Island" },
	{ "YT", "Yukon" }, { "NT", "Northwest Territories" }, { "NU", "Nunavut" }, { 0, 0 } };

/* can_units: abbreviation (case-sensitive), singular, plural; longest first */
static const struct { const char *ab, *one, *many; } can_units[] = {
	{ "km/h", "kilometre per hour", "kilometres per hour" },
	{ "km\xB2", "square kilometre", "square kilometres" }, { "km2", "square kilometre", "square kilometres" },
	{ "m\xB2", "square metre", "square metres" }, { "m2", "square metre", "square metres" },
	{ "\xB0" "C", "degree Celsius", "degrees Celsius" }, { "\xB0" "F", "degree Fahrenheit", "degrees Fahrenheit" },
	{ "kWh", "kilowatt hour", "kilowatt hours" }, { "kPa", "kilopascal", "kilopascals" },
	{ "km", "kilometre", "kilometres" }, { "cm", "centimetre", "centimetres" }, { "mm", "millimetre", "millimetres" },
	{ "kg", "kilogram", "kilograms" }, { "mg", "milligram", "milligrams" }, { "mL", "millilitre", "millilitres" },
	{ "ml", "millilitre", "millilitres" }, { "kW", "kilowatt", "kilowatts" }, { "ha", "hectare", "hectares" },
	{ "L", "litre", "litres" }, { "g", "gram", "grams" }, { "m", "metre", "metres" }, { 0, 0, 0 } };

/* last non-space character already written */
static int lastch(obuf *o)
{
	size_t i = o->n;
	while (i > 0 && o->p[i - 1] == ' ') i--;
	return i ? (unsigned char)o->p[i - 1] : 0;
}

char *can_norm(const char *t)
{
	obuf o = { 0, 0, 0 };
	size_t i = 0, n = strlen(t);
	int depth = 0;
	while (i < n)
	{
		unsigned char c = (unsigned char)t[i];
		int prev = i ? (unsigned char)t[i - 1] : 0;
		if (c == '[') depth++;
		if (c == ']' && depth > 0) { depth--; oput(&o, t + i, 1); i++; continue; }
		if (depth) { oput(&o, t + i, 1); i++; continue; }

		if (!isaln(prev))
		{
			/* ISO date yyyy-mm-dd */
			if (i + 10 <= n && isdig(t[i]) && isdig(t[i+1]) && isdig(t[i+2]) && isdig(t[i+3]) && t[i+4] == '-' &&
				isdig(t[i+5]) && isdig(t[i+6]) && t[i+7] == '-' && isdig(t[i+8]) && isdig(t[i+9]) && !isaln(t[i+10]))
			{
				int mo = (t[i+5] - '0') * 10 + t[i+6] - '0', d = (t[i+8] - '0') * 10 + t[i+9] - '0';
				if (mo >= 1 && mo <= 12 && d >= 1 && d <= 31)
				{
					char b[40]; int k = 0;
					ostr(&o, can_months[mo - 1]); ostr(&o, " ");
					if (d >= 10) b[k++] = '0' + d / 10;
					b[k++] = '0' + d % 10; b[k++] = ','; b[k++] = ' ';
					memcpy(b + k, t + i, 4); k += 4; b[k] = 0;
					ostr(&o, b); i += 10; continue;
				}
			}
			/* postal code A1A 1A1 / A1A1A1 / A1A-1A1 */
			if (i + 6 <= n && isup(t[i]) && in_set("ABCEGHJKLMNPRSTVXY", t[i]) && isdig(t[i+1]) && isup(t[i+2]))
			{
				size_t j = i + 3;
				if (j < n && (t[j] == ' ' || t[j] == '-')) j++;
				if (j + 3 <= n && isdig(t[j]) && isup(t[j+1]) && isdig(t[j+2]) && (j + 3 == n || !isaln(t[j+3])))
				{
					char a[4] = { t[i], 0 }, b2[4] = { t[i+1], 0 }, c2[4] = { t[i+2], 0 };
					char d[4] = { t[j], 0 }, e[4] = { t[j+1], 0 }, f[4] = { t[j+2], 0 };
					/* a lone capital A would be read as the article: say it with the word eh (= the letter's name) */
					ostr(&o, a[0] == 'A' ? "eh" : a); ostr(&o, " "); ostr(&o, b2); ostr(&o, " ");
					ostr(&o, c2[0] == 'A' ? "eh" : c2); ostr(&o, ", "); ostr(&o, d); ostr(&o, " ");
					ostr(&o, e[0] == 'A' ? "eh" : e); ostr(&o, " "); ostr(&o, f);
					i = j + 3; continue;
				}
			}
			/* province code after a comma */
			if (isup(c) && lastch(&o) == ',')
			{
				int k;
				for (k = 0; can_prov[k].code; k++)
				{
					size_t L = strlen(can_prov[k].code);
					if (i + L <= n && !strncmp(t + i, can_prov[k].code, L) && (i + L == n || !islet(t[i + L])))
					{
						ostr(&o, can_prov[k].name); i += L; break;
					}
				}
				if (can_prov[k].code) continue;
			}
			/* Hwy / Hwy. + number */
			if ((c == 'H' || c == 'h') && i + 3 < n && (t[i+1] | 32) == 'w' && (t[i+2] | 32) == 'y' && !islet(t[i+3]))
			{
				size_t j = i + 3, s0, L;
				if (t[j] == '.') j++;
				while (j < n && t[j] == ' ') j++;
				s0 = j;
				while (j < n && isdig(t[j])) j++;
				L = j - s0;
				if (L > 0 && (j == n || !isaln(t[j])))
				{
					ostr(&o, "Highway ");
					if (L == 3 && t[s0+1] == '0' && t[s0+2] != '0')	/* 401 -> 4 oh 1 */
					{
						char b[16] = { t[s0], ' ', 'o', 'h', ' ', t[s0+2], 0 };
						ostr(&o, b);
					}
					else oput(&o, t + s0, L);
					i = j; continue;
				}
			}
			/* C$amount -> $amount Canadian */
			if (c == 'C' && i + 2 < n && t[i+1] == '$' && isdig(t[i+2]))
			{
				size_t j = i + 2;
				while (j < n && (isdig(t[j]) || ((t[j] == '.' || t[j] == ',') && j + 1 < n && isdig(t[j+1])))) j++;
				ostr(&o, "$"); oput(&o, t + i + 2, j - i - 2); ostr(&o, " Canadian");
				i = j; continue;
			}
			/* Ste. -> Saint */
			if (c == 'S' && i + 4 <= n && t[i+1] == 't' && t[i+2] == 'e' && t[i+3] == '.' && (i + 4 == n || t[i+4] == ' '))
			{
				ostr(&o, "Saint"); i += 4; continue;
			}
			/* CAD after an amount -> Canadian */
			if (c == 'C' && i + 3 <= n && t[i+1] == 'A' && t[i+2] == 'D' && (i + 3 == n || !islet(t[i+3])) && isdig(lastch(&o)))
			{
				ostr(&o, "Canadian dollars"); i += 3; continue;
			}
			/* number + metric unit */
			if (isdig(c) || ((c == '-' || c == '+') && i + 1 < n && isdig(t[i+1])))
			{
				size_t j = i, s0 = i, k2, u;
				int neg = 0;
				if (c == '-' || c == '+') { neg = (c == '-'); j++; s0 = j; }
				while (j < n && (isdig(t[j]) || ((t[j] == '.' || t[j] == ',') && j + 1 < n && isdig(t[j+1])))) j++;
				k2 = j;
				if (k2 < n && t[k2] == ' ') k2++;
				for (u = 0; can_units[u].ab; u++)
				{
					size_t L = strlen(can_units[u].ab);
					if (k2 + L <= n && !strncmp(t + k2, can_units[u].ab, L) && (k2 + L == n || !isaln(t[k2 + L])))
					{
						int one = (j - s0 == 1 && t[s0] == '1');
						if (neg) ostr(&o, "minus ");
						else if (c == '+') ostr(&o, "plus ");
						oput(&o, t + s0, j - s0); ostr(&o, " ");
						ostr(&o, one ? can_units[u].one : can_units[u].many);
						i = k2 + L; break;
					}
				}
				if (can_units[u].ab) continue;
				/* 7.50 CAD -> $7.50 Canadian */
				if (!neg && c != '+' && k2 + 3 <= n && !strncmp(t + k2, "CAD", 3) && (k2 + 3 == n || !islet(t[k2 + 3])))
				{
					ostr(&o, "$"); oput(&o, t + s0, j - s0); ostr(&o, " Canadian"); i = k2 + 3; continue;
				}
				oput(&o, t + i, j - i); i = j; continue;	/* plain number: copy it whole */
			}
		}
		oput(&o, t + i, 1); i++;
	}
	if (!o.p) { o.p = (char *)malloc(1); if (o.p) o.p[0] = 0; }
	return o.p;
}

#ifdef CAN_NORM_TEST
#include <stdio.h>
int main(int argc, char **argv)
{
	char line[4096];
	while (fgets(line, sizeof line, stdin)) { char *r = can_norm(line); fputs(r, stdout); free(r); }
	return 0;
}
#endif
