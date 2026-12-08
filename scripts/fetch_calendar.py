import datetime
import os
import sys

from google.auth.transport.requests import Request
from google.oauth2.credentials import Credentials
from google_auth_oauthlib.flow import InstalledAppFlow
from googleapiclient.discovery import build

SCOPES = ["https://www.googleapis.com/auth/calendar.readonly"]
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
CREDENTIALS_FILE = os.path.join(SCRIPT_DIR, "credentials.json")
TOKEN_FILE = os.path.join(SCRIPT_DIR, "token.json")
CACHE_FILE = os.path.join(os.path.dirname(SCRIPT_DIR), "calendar_cache.txt")
PHYSICAL_PREFIX = "[Physical] "


def get_credentials():
    creds = None
    if os.path.exists(TOKEN_FILE):
        creds = Credentials.from_authorized_user_file(TOKEN_FILE, SCOPES)
    if not creds or not creds.valid:
        if creds and creds.expired and creds.refresh_token:
            creds.refresh(Request())
        else:
            if not os.path.exists(CREDENTIALS_FILE):
                raise FileNotFoundError("Missing scripts/credentials.json")
            flow = InstalledAppFlow.from_client_secrets_file(CREDENTIALS_FILE, SCOPES)
            creds = flow.run_local_server(port=0)
        with open(TOKEN_FILE, "w") as token:
            token.write(creds.to_json())
    return creds


def parse_event_time(event_time):
    dt_str = event_time.get("dateTime")
    if dt_str:
        dt = datetime.datetime.fromisoformat(dt_str.replace("Z", "+00:00"))
        return int(dt.timestamp()), True
    date_str = event_time.get("date")
    if date_str:
        dt = datetime.datetime.strptime(date_str, "%Y-%m-%d")
        return int(dt.timestamp()), False
    return None, False


def load_existing_physical_alarms(now_ts):
    preserved = []
    if not os.path.exists(CACHE_FILE):
        return preserved
    with open(CACHE_FILE, "r", encoding="utf-8") as f:
        for line in f:
            parts = line.strip().split("|", 2)
            if len(parts) == 3 and parts[1] == "ALARM" and parts[2].startswith(PHYSICAL_PREFIX):
                try:
                    p_ts = int(parts[0])
                    if p_ts + 60 > now_ts:
                        preserved.append((p_ts, "ALARM", parts[2][:60]))
                except ValueError:
                    pass
    return preserved


def main():
    creds = get_credentials()
    service = build("calendar", "v3", credentials=creds)

    now_dt = datetime.datetime.now(datetime.timezone.utc)
    now_utc = now_dt.isoformat()
    now_ts = int(now_dt.timestamp())

    calendars = service.calendarList().list().execute().get("items", [])
    collected = load_existing_physical_alarms(now_ts)

    for cal in calendars:
        cal_id = cal.get("id", "")
        if not cal_id or "#holiday" in cal_id or "#contacts" in cal_id:
            continue
        if not cal.get("primary") and not cal.get("selected", False):
            continue

        events_result = (
            service.events()
            .list(
                calendarId=cal_id,
                timeMin=now_utc,
                maxResults=50,
                singleEvents=True,
                orderBy="startTime",
            )
            .execute()
        )
        for event in events_result.get("items", []):
            ts, has_time = parse_event_time(event.get("start", {}))
            if ts is None:
                continue
            summary = event.get("summary", "Event").replace("|", "-").replace("\n", " ")[:60]
            ev_type = "ALARM" if (has_time and "alarm" in summary.lower()) else "GENERAL"
            collected.append((ts, ev_type, summary))

    collected.sort(key=lambda item: item[0])
    with open(CACHE_FILE, "w", encoding="utf-8") as f:
        for ts, ev_type, summary in collected[:250]:
            f.write(f"{ts}|{ev_type}|{summary}\n")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"Calendar sync error: {exc}", file=sys.stderr)
        sys.exit(1)
