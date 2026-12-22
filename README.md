# Skyward — INR flight booking & admin portal

An original local demo website with a traveller portal and separate administrator portal, all prices in Indian rupees (₹).

## Run in VS Code (Windows)

1. Extract the ZIP. Open the extracted `Skyward_INR_Admin` folder in VS Code.
2. Select **Terminal > New Terminal** and run:

   ```powershell
   python server.py
   ```

   If Windows cannot find `python`, try `py server.py`.
3. Open **http://127.0.0.1:8000** in your browser.
4. Keep the terminal running. Press Ctrl+C to stop the server.

There is no npm install, pip install, compiler, API key, or external service. Python 3.10 or newer is the only runtime requirement. You can also double-click `START_SKYWARD.bat` on Windows to launch the server and open your browser. If port 8000 is busy, use `python server.py --port 8001` and visit http://127.0.0.1:8001.

**Do not open index.html using Live Server or by double-clicking the HTML file.** This version uses the local Python backend for login, saving and admin management.

## Demo accounts

| Portal | Email | Password |
| --- | --- | --- |
| Traveller | user@skyward.local | User@123 |
| Administrator | admin@skyward.local | Admin@123 |

Select **Traveller** or **Administrator** on the login page. Use the corresponding demo credentials or the **Use demo** button. Users can also register new traveller accounts. You cannot register an administrator from the public login page.

To test admin and traveller simultaneously, open one in a separate browser profile or incognito/private window. The same browser profile shares one session. Use **Log out** to switch roles.

## Test the project

- Sign in as the traveller and find a flight.
- Select a flight, choose a seat, and confirm a demo booking.
- Sign out, select Administrator, sign in, and open **Manage bookings**.
- Your new booking will appear in the admin portal. Use **View** to view its details, or **Cancel** to cancel it and refund the traveller's demo wallet.
- Sign in as traveller again to see the updated status. All changes persist in the local SQLite database.

## Project files

- `server.py` — local Python HTTP server and JSON APIs, SQLite database, hashed passwords, session cookies and role-based authorization.
- `dist/index.html`, `dist/app.js` — traveller dashboard, search, booking, seats, wallet, analytics, reports and settings.
- `dist/login.html`, `dist/login.js` — login and traveller registration.
- `dist/admin.html`, `dist/admin.js` — admin overview, bookings, users, transactions, cancellation and CSV export.
- `dist/style.css`, `dist/auth.css` — responsive styles and themes.
- `test_server.py` — backend smoke test; run `python test_server.py` to verify role protection, registration, persisted booking, cancellation/refund and logout using a temporary database.

The database `skyward.db` will be created automatically on first run. It is not included in the ZIP. To reset everything, stop the server and delete that database file, then restart. The two demo accounts and sample data are recreated.

## Important

All schedules, fares, wallet credits, and historical analytics are fictional. The prices are sample INR values, not a live exchange rate. No real flights, payments or external requests take place. This is a local academic demo only, not production security or a real booking platform. Demo credentials are intentionally public in the login UI. The server is bound to your machine's loopback address; don't expose it to the internet. Don't enter real personal passwords or payment details. The user's own fictional workspace is editable in the browser, so it is not a trusted financial ledger.
