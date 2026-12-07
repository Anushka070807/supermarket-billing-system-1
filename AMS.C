/*
 * FreshMart Supermarket Billing System (console version in C)
 * Compile:  gcc supermarket_billing.c -o billing
 * Run:      ./billing        (Windows: billing.exe)
 *
 * Features: product catalogue, add by barcode or name, change quantity,
 * remove items, discount, per-item GST, Cash/UPI/Card payment,
 * receipt printing, receipts saved to bills.txt, daily sales summary.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#define MAX_CART 50
#define LINE 34

typedef struct {
    char code[8];
    char name[40];
    char cat[16];
    float price;
    int gst;          /* GST percent: 0, 5, 12, 18, 28 */
} Product;

typedef struct {
    int idx;          /* index into products[] */
    int qty;
} CartLine;

/* ---- To add a product, add one row here (same as the website) ---- */
Product products[] = {
    {"1001", "Basmati rice 1 kg",   "Grocery",   120, 5},
    {"1002", "Toor dal 1 kg",       "Grocery",   165, 5},
    {"1003", "Atta 5 kg",           "Grocery",   260, 0},
    {"1004", "Sugar 1 kg",          "Grocery",    48, 5},
    {"1005", "Sunflower oil 1 L",   "Grocery",   145, 5},
    {"1006", "Salt 1 kg",           "Grocery",    25, 0},
    {"1007", "Moong dal 1 kg",      "Grocery",   140, 5},
    {"1008", "Jaggery 500 g",       "Grocery",    55, 0},
    {"1009", "Red chilli powder",   "Grocery",    70, 5},
    {"2001", "Milk 500 ml",         "Dairy",      30, 0},
    {"2002", "Curd 400 g",          "Dairy",      40, 0},
    {"2003", "Paneer 200 g",        "Dairy",      90, 5},
    {"2004", "Butter 100 g",        "Dairy",      58, 12},
    {"3001", "Bananas 1 dozen",     "Produce",    60, 0},
    {"3002", "Tomatoes 1 kg",       "Produce",    35, 0},
    {"3003", "Onions 1 kg",         "Produce",    40, 0},
    {"3004", "Apples 1 kg",         "Produce",   180, 0},
    {"4001", "Potato chips",        "Snacks",     20, 12},
    {"4002", "Biscuits",            "Snacks",     30, 18},
    {"4003", "Chocolate bar",       "Snacks",     50, 18},
    {"5001", "Cola 750 ml",         "Drinks",     40, 28},
    {"5002", "Orange juice 1 L",    "Drinks",    110, 12},
    {"5003", "Tea 250 g",           "Drinks",    130, 5},
    {"6001", "Soap pack of 3",      "Household", 105, 18},
    {"6002", "Detergent 1 kg",      "Household", 135, 18},
    {"6003", "Toothpaste",          "Household",  85, 18}
};
const int NPROD = sizeof(products) / sizeof(products[0]);

CartLine cart[MAX_CART];
int cart_count = 0;
float discount_pct = 0;
int bill_no = 1;
int bills_today = 0;
float sales_today = 0;

/* ---------- input helpers ---------- */
void read_line(const char *prompt, char *buf, int size) {
    printf("%s", prompt);
    if (!fgets(buf, size, stdin)) { buf[0] = '\0'; return; }
    buf[strcspn(buf, "\n")] = '\0';
}

float read_float(const char *prompt) {
    char buf[40];
    read_line(prompt, buf, sizeof buf);
    return (float)atof(buf);
}

int read_int(const char *prompt) {
    char buf[40];
    read_line(prompt, buf, sizeof buf);
    return atoi(buf);
}

int contains_ci(const char *text, const char *word) {
    char t[64], w[64];
    int i;
    for (i = 0; text[i] && i < 63; i++) t[i] = tolower((unsigned char)text[i]);
    t[i] = '\0';
    for (i = 0; word[i] && i < 63; i++) w[i] = tolower((unsigned char)word[i]);
    w[i] = '\0';
    return strstr(t, w) != NULL;
}

/* ---------- product lookup ---------- */
int find_product(const char *key) {
    int i;
    for (i = 0; i < NPROD; i++)
        if (strcmp(products[i].code, key) == 0) return i;
    for (i = 0; i < NPROD; i++)
        if (contains_ci(products[i].name, key)) return i;
    return -1;
}

void show_products(void) {
    int i;
    char last[16] = "";
    printf("\n%-6s %-24s %10s %5s\n", "Code", "Product", "Price(Rs)", "GST%");
    printf("--------------------------------------------------\n");
    for (i = 0; i < NPROD; i++) {
        if (strcmp(last, products[i].cat) != 0) {
            printf("[%s]\n", products[i].cat);
            strcpy(last, products[i].cat);
        }
        printf("%-6s %-24s %10.2f %4d%%\n", products[i].code, products[i].name,
               products[i].price, products[i].gst);
    }
}

/* ---------- cart operations ---------- */
int find_in_cart(int idx) {
    int i;
    for (i = 0; i < cart_count; i++)
        if (cart[i].idx == idx) return i;
    return -1;
}

void add_item(void) {
    char key[40];
    int idx, qty, pos;
    read_line("Enter barcode or product name: ", key, sizeof key);
    if (key[0] == '\0') return;
    idx = find_product(key);
    if (idx < 0) {
        printf("No product found for \"%s\". Check the barcode or try the name.\n", key);
        return;
    }
    qty = read_int("Quantity (default 1): ");
    if (qty < 1) qty = 1;
    pos = find_in_cart(idx);
    if (pos >= 0) {
        cart[pos].qty += qty;
    } else if (cart_count < MAX_CART) {
        cart[cart_count].idx = idx;
        cart[cart_count].qty = qty;
        cart_count++;
    } else {
        printf("Bill is full (%d items). Generate this bill first.\n", MAX_CART);
        return;
    }
    printf("Added: %d x %s\n", qty, products[idx].name);
}

void remove_item(void) {
    char key[40];
    int idx, pos, qty, i;
    if (cart_count == 0) { printf("Bill is empty.\n"); return; }
    read_line("Barcode or name to remove: ", key, sizeof key);
    idx = find_product(key);
    pos = (idx >= 0) ? find_in_cart(idx) : -1;
    if (pos < 0) { printf("That item is not on the bill.\n"); return; }
    qty = read_int("Quantity to remove (0 = remove all): ");
    if (qty <= 0 || qty >= cart[pos].qty) {
        for (i = pos; i < cart_count - 1; i++) cart[i] = cart[i + 1];
        cart_count--;
        printf("Item removed.\n");
    } else {
        cart[pos].qty -= qty;
        printf("Quantity updated.\n");
    }
}

/* ---------- billing maths ---------- */
typedef struct { float sub, disc, gst, exact; int total; } Totals;

Totals calculate(void) {
    Totals t = {0, 0, 0, 0, 0};
    float d = discount_pct / 100.0f;
    int i;
    for (i = 0; i < cart_count; i++) {
        Product *p = &products[cart[i].idx];
        float line = p->price * cart[i].qty;
        t.sub += line;
        t.gst += line * (1 - d) * p->gst / 100.0f;
    }
    t.disc = t.sub * d;
    t.exact = t.sub - t.disc + t.gst;
    t.total = (int)(t.exact + 0.5f);   /* round to nearest rupee */
    return t;
}

void view_bill(void) {
    int i;
    Totals t;
    if (cart_count == 0) { printf("\nBill is empty. Add items from the menu.\n"); return; }
    t = calculate();
    printf("\n--- Current bill #%04d ---\n", bill_no);
    printf("%-22s %4s %9s\n", "Item", "Qty", "Amount");
    for (i = 0; i < cart_count; i++) {
        Product *p = &products[cart[i].idx];
        printf("%-22s %4d %9.2f\n", p->name, cart[i].qty, p->price * cart[i].qty);
    }
    printf("--------------------------------------\n");
    printf("%-27s %9.2f\n", "Subtotal", t.sub);
    printf("%-27s %9.2f\n", "Discount", -t.disc);
    printf("%-27s %9.2f\n", "GST", t.gst);
    printf("%-27s %9d\n", "TOTAL (rounded)", t.total);
}

void set_discount(void) {
    float d = read_float("Discount % (0 to 50): ");
    if (d < 0 || d > 50) {
        printf("Discount must be between 0 and 50.\n");
        return;
    }
    discount_pct = d;
    printf("Discount set to %.1f%%\n", d);
}

/* ---------- receipt ---------- */
void line_out(FILE *f, const char *a, const char *b) {
    int pad = LINE - (int)strlen(a) - (int)strlen(b);
    if (pad < 1) pad = 1;
    fprintf(f, "%s%*s%s\n", a, pad, "", b);
}

void print_receipt(FILE *f, Totals t, const char *mode, float cash) {
    char left[64], right[32], when[40];
    int i;
    time_t now = time(NULL);
    strftime(when, sizeof when, "%d-%m-%Y %H:%M", localtime(&now));

    fprintf(f, "\n      FRESHMART SUPERMARKET\n");
    fprintf(f, "   Hyderabad - GSTIN 36ABCDE1234F1Z5\n");
    fprintf(f, "----------------------------------\n");
    fprintf(f, "Bill #%04d\n%s\n", bill_no, when);
    fprintf(f, "----------------------------------\n");
    for (i = 0; i < cart_count; i++) {
        Product *p = &products[cart[i].idx];
        fprintf(f, "%s\n", p->name);
        sprintf(left, "  %d x %.2f (GST %d%%)", cart[i].qty, p->price, p->gst);
        sprintf(right, "%.2f", p->price * cart[i].qty);
        line_out(f, left, right);
    }
    fprintf(f, "----------------------------------\n");
    sprintf(right, "%.2f", t.sub);            line_out(f, "Subtotal", right);
    sprintf(right, "-%.2f", t.disc);          line_out(f, "Discount", right);
    sprintf(right, "%.2f", t.gst);            line_out(f, "GST", right);
    sprintf(right, "%.2f", t.total - t.exact); line_out(f, "Round off", right);
    fprintf(f, "==================================\n");
    sprintf(right, "Rs.%d.00", t.total);      line_out(f, "TOTAL", right);
    fprintf(f, "==================================\n");
    fprintf(f, "Paid by: %s\n", mode);
    if (strcmp(mode, "Cash") == 0) {
        sprintf(right, "%.2f", cash);              line_out(f, "Cash", right);
        sprintf(right, "%.2f", cash - t.total);    line_out(f, "Change", right);
    }
    fprintf(f, "\n   Thank you! Visit again.\n");
}

void checkout(void) {
    Totals t;
    int choice;
    char mode[8];
    float cash = 0;
    FILE *f;

    if (cart_count == 0) { printf("Bill is empty. Nothing to generate.\n"); return; }
    t = calculate();
    view_bill();

    printf("\nPayment: 1) Cash  2) UPI  3) Card\n");
    choice = read_int("Choose: ");
    if (choice == 2) strcpy(mode, "UPI");
    else if (choice == 3) strcpy(mode, "Card");
    else strcpy(mode, "Cash");

    if (strcmp(mode, "Cash") == 0) {
        cash = read_float("Cash received (Rs): ");
        if (cash < t.total) {
            printf("Cash received is less than the total of Rs.%d. Bill not generated.\n", t.total);
            return;
        }
    }

    print_receipt(stdout, t, mode, cash);

    f = fopen("bills.txt", "a");            /* keep a record of every bill */
    if (f) { print_receipt(f, t, mode, cash); fclose(f); }
    else printf("(Could not save to bills.txt)\n");

    bills_today++;
    sales_today += t.total;
    bill_no++;
    cart_count = 0;
    discount_pct = 0;
}

void summary(void) {
    printf("\n--- Today's summary ---\n");
    printf("Bills generated : %d\n", bills_today);
    printf("Total sales     : Rs.%.2f\n", sales_today);
}

int main(void) {
    int choice;
    printf("=====================================\n");
    printf("   FRESHMART SUPERMARKET BILLING\n");
    printf("=====================================\n");
    do {
        printf("\n1. Show products\n2. Add item to bill\n3. Remove item\n");
        printf("4. View bill\n5. Set discount\n6. Generate bill and pay\n");
        printf("7. Today's summary\n0. Exit\n");
        choice = read_int("Choose an option: ");
        switch (choice) {
            case 1: show_products(); break;
            case 2: add_item();      break;
            case 3: remove_item();   break;
            case 4: view_bill();     break;
            case 5: set_discount();  break;
            case 6: checkout();      break;
            case 7: summary();       break;
            case 0: summary(); printf("Goodbye!\n"); break;
            default: printf("Please enter a number from the menu.\n");
        }
    } while (choice != 0);
    return 0;
}