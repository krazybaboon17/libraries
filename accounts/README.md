# accounts

Accounts for a website in [Kurz](https://kurz-lang.github.io/kurz/): signing up, logging in and out, and roles. It needs a Kurz newer than 0.0.21.

```
kurz install accounts
```

```
use accounts

members := open_accounts("app.db")

serve(8000, {
    "GET /private" = request => page("Hello {escape_html(members.need(request).name)}")
    "POST /signup" = request => members.sign_up(request)
    "POST /login" = request => members.log_in(request)
    "POST /logout" = request => members.log_out(request)
})
```

The forms for `/signup` and `/login` are yours, with the fields `name` and `password`. [example.kurz](example.kurz) is a whole site.

| Function | What it does |
|---|---|
| `open_accounts(file, days = 30)` | Opens the accounts in this database, which can be the one of your own tables. A login lasts this many days |
| `members.sign_up(request, next = "/")` | Makes an account from a form, logs the browser in and opens the address `next` |
| `members.log_in(request, next = "/")`, `members.log_out(request, next = "/")` | The same for logging in and out |
| `members.need(request, role = "")` | The account of who asks: `.id`, `.name`, `.role`, `.since`. Without a login it stops with the status 401, and with another role with 403 |
| `members.visitor(request)` | The account of who asks, or `nothing` |
| `members.add(name, password, role = "")` | Makes an account, such as the first admin when the program starts |
| `members.change_password(account, old, new)` | Also logs out every browser of the account |
| `members.all` | The table of accounts, for `members.all.where("role = ?", "admin")` or `members.all.save(account)` |

## What it takes care of

- Passwords are kept as `hash_password` makes them, and of a login only a fingerprint. A copy of the database lets nobody in.
- After 5 wrong passwords for a name from one address, that address waits 15 minutes for this name. There is also a limit for each address and each name.
- An unknown name takes as long as a wrong password, and gets the same message.
- Scripts cannot read the cookie, and other sites cannot send forms in the name of your visitors.

## What it does not do

- It sends no emails, so there is no "forgot my password". An admin can set a new one: `account.password = hash_password(new)`, then `members.all.save(account)`.
- Checking a password takes most of a second of one processor, on purpose. Signing up and logging in do that in the background, so nobody else waits, but `add`, `check_login` and `change_password` make the others wait.
- Use HTTPS on the internet. Behind a proxy all visitors have the address of the proxy, so the limit for one address counts for all of them together.
