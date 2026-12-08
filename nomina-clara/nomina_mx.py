"""Calculadora local de nómina por horas para México (referencias 2026).

Herramienta educativa. No sustituye un cálculo fiscal, CFDI de nómina ni SUA.
Requiere Python 3.10+; Tkinter suele venir incluido en Windows.
"""

from __future__ import annotations

import tkinter as tk
from tkinter import ttk
import webbrowser


# Anexo 8 RMF 2026, tarifa de retenciones por periodo (SAT/DOF).
# Cada renglón: límite inferior, cuota fija, tasa marginal.
TARIFAS = {
    "Semanal (7 días)": [
        (0.01, 0.00, .0192), (194.47, 3.71, .064), (1650.68, 96.95, .1088),
        (2900.88, 232.96, .16), (3372.12, 308.35, .1792), (4037.33, 427.56, .2136),
        (8142.76, 1304.45, .2352), (12834.09, 2407.86, .30), (24502.46, 5908.35, .32),
        (32669.92, 8521.94, .34), (98009.67, 30737.49, .35),
    ],
    "Quincenal (15 días)": [
        (.01, 0, .0192), (416.71, 7.95, .064), (3537.16, 207.75, .1088),
        (6216.16, 499.20, .16), (7225.96, 660.75, .1792), (8651.41, 916.20, .2136),
        (17448.76, 2795.25, .2352), (27501.61, 5159.70, .30), (52505.26, 12660.75, .32),
        (70006.96, 18261.30, .34), (210020.71, 65866.05, .35),
    ],
    "Mensual": [
        (.01, 0, .0192), (844.60, 16.22, .064), (7168.52, 420.95, .1088),
        (12598.03, 1011.68, .16), (14644.65, 1339.14, .1792), (17533.65, 1856.84, .2136),
        (35362.84, 5665.16, .2352), (55736.69, 10457.09, .30), (106410.51, 25659.23, .32),
        (141880.67, 37009.69, .34), (425642.00, 133488.54, .35),
    ],
}

MINIMOS = {"Zona general": 315.04, "Frontera norte": 440.87}


def isr_por_periodo(base: float, periodo: str) -> float:
    """Retención estimada por tarifa progresiva oficial, antes del subsidio."""
    if base <= 0:
        return 0.0
    tramo = TARIFAS[periodo][0]
    for fila in TARIFAS[periodo]:
        if base >= fila[0]:
            tramo = fila
        else:
            break
    limite, cuota, tasa = tramo
    return max(0.0, cuota + (base - limite) * tasa)


class NominaApp(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title("Nómina Clara · México")
        self.geometry("1020x760")
        self.minsize(900, 680)
        self.configure(bg="#f3f6f8")
        self.vars: dict[str, tk.StringVar] = {}
        self._styles()
        self._layout()
        self.calcular()

    def _styles(self) -> None:
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("TFrame", background="#f3f6f8")
        style.configure("Card.TFrame", background="#ffffff")
        style.configure("TLabel", background="#f3f6f8", foreground="#243342", font=("Segoe UI", 10))
        style.configure("Card.TLabel", background="#ffffff", foreground="#243342", font=("Segoe UI", 10))
        style.configure("Title.TLabel", background="#f3f6f8", foreground="#102a43", font=("Segoe UI", 23, "bold"))
        style.configure("Sub.TLabel", background="#f3f6f8", foreground="#526779", font=("Segoe UI", 10))
        style.configure("Section.TLabel", background="#ffffff", foreground="#102a43", font=("Segoe UI", 12, "bold"))
        style.configure("Net.TLabel", background="#ffffff", foreground="#087e6b", font=("Segoe UI", 27, "bold"))
        style.configure("Muted.TLabel", background="#ffffff", foreground="#687b8b", font=("Segoe UI", 9))
        style.configure("TEntry", padding=7, fieldbackground="#fbfcfd")
        style.configure("TCombobox", padding=6)
        style.configure("Accent.TButton", background="#087e6b", foreground="white", padding=(14, 9), font=("Segoe UI", 10, "bold"))
        style.map("Accent.TButton", background=[("active", "#066858")])
        style.configure("TButton", padding=(10, 7))

    def _var(self, key: str, default: str) -> tk.StringVar:
        self.vars[key] = tk.StringVar(value=default)
        return self.vars[key]

    def _layout(self) -> None:
        outer = ttk.Frame(self, padding=(26, 20))
        outer.pack(fill="both", expand=True)
        ttk.Label(outer, text="Nómina Clara", style="Title.TLabel").pack(anchor="w")
        ttk.Label(outer, text="Estimación de pago por horas · México · parámetros oficiales 2026", style="Sub.TLabel").pack(anchor="w", pady=(2, 16))

        body = ttk.Frame(outer)
        body.pack(fill="both", expand=True)
        body.columnconfigure(0, weight=1, uniform="col")
        body.columnconfigure(1, weight=1, uniform="col")
        body.rowconfigure(0, weight=1)
        self.inputs = ttk.Frame(body, style="Card.TFrame", padding=20)
        self.inputs.grid(row=0, column=0, sticky="nsew", padx=(0, 10))
        self.results = ttk.Frame(body, style="Card.TFrame", padding=20)
        self.results.grid(row=0, column=1, sticky="nsew", padx=(10, 0))
        self._input_form()
        self._result_panel()

        ttk.Label(outer, text="Herramienta de estimación. Revisa la sección de referencias y límites antes de usarlo para una nómina real.", style="Sub.TLabel", wraplength=950).pack(anchor="w", pady=(13, 0))

    def _field(self, parent: ttk.Frame, row: int, label: str, key: str, default: str, hint: str | None = None) -> None:
        ttk.Label(parent, text=label, style="Card.TLabel").grid(row=row, column=0, sticky="w", pady=(8, 2))
        entry = ttk.Entry(parent, textvariable=self._var(key, default), width=18)
        entry.grid(row=row, column=1, sticky="ew", pady=(8, 2))
        if hint:
            ttk.Label(parent, text=hint, style="Muted.TLabel").grid(row=row + 1, column=0, columnspan=2, sticky="w", pady=(0, 2))

    def _input_form(self) -> None:
        p = self.inputs
        p.columnconfigure(1, weight=1)
        ttk.Label(p, text="Datos del periodo", style="Section.TLabel").grid(row=0, column=0, columnspan=2, sticky="w", pady=(0, 5))
        self._field(p, 1, "Tarifa por hora (MXN)", "tarifa", "60.00")
        self._field(p, 2, "Horas ordinarias trabajadas", "horas", "160", "Horas del periodo, sin incluir horas extra.")
        self._field(p, 4, "Horas extra esta semana", "extra", "0", "Primeras 9 semanales al doble; excedentes al triple.")
        self._field(p, 6, "Otros ingresos gravables (MXN)", "otros", "0.00")
        self._field(p, 7, "Descuentos / préstamos (MXN)", "descuentos", "0.00")
        self._field(p, 8, "Retención IMSS trabajador (MXN)", "imss", "0.00", "Captura el importe de tu recibo o cálculo SUA; no es una tasa fija.")
        self._field(p, 10, "Horas de jornada diaria", "jornada", "8")

        ttk.Label(p, text="Frecuencia de pago", style="Card.TLabel").grid(row=11, column=0, sticky="w", pady=(10, 2))
        self._var("periodo", "Mensual")
        ttk.Combobox(p, textvariable=self.vars["periodo"], values=list(TARIFAS), state="readonly").grid(row=11, column=1, sticky="ew", pady=(10, 2))
        ttk.Label(p, text="Zona de salario mínimo", style="Card.TLabel").grid(row=12, column=0, sticky="w", pady=(8, 2))
        self._var("zona", "Zona general")
        ttk.Combobox(p, textvariable=self.vars["zona"], values=list(MINIMOS), state="readonly").grid(row=12, column=1, sticky="ew", pady=(8, 2))

        ttk.Button(p, text="Calcular nómina", style="Accent.TButton", command=self.calcular).grid(row=13, column=0, columnspan=2, sticky="ew", pady=(18, 0))
        for v in self.vars.values():
            v.trace_add("write", lambda *_: self.calcular())

    def _result_panel(self) -> None:
        p = self.results
        p.columnconfigure(0, weight=1)
        ttk.Label(p, text="Resumen del pago", style="Section.TLabel").grid(row=0, column=0, sticky="w")
        ttk.Label(p, text="NETO ESTIMADO", style="Muted.TLabel").grid(row=1, column=0, sticky="w", pady=(18, 0))
        self.neto = ttk.Label(p, text="$0.00", style="Net.TLabel")
        self.neto.grid(row=2, column=0, sticky="w", pady=(0, 12))
        self.rows: dict[str, ttk.Label] = {}
        for i, key in enumerate(("ordinario", "extra_doble", "extra_triple", "otros", "bruto", "isr", "imss", "descuentos"), start=3):
            row = ttk.Frame(p, style="Card.TFrame")
            row.grid(row=i, column=0, sticky="ew", pady=3)
            row.columnconfigure(0, weight=1)
            labels = {"ordinario":"Salario ordinario", "extra_doble":"Horas extra al doble", "extra_triple":"Horas extra al triple", "otros":"Otros ingresos", "bruto":"Percepciones brutas", "isr":"ISR estimado", "imss":"IMSS trabajador", "descuentos":"Otros descuentos"}
            ttk.Label(row, text=labels[key], style="Card.TLabel").grid(row=0, column=0, sticky="w")
            self.rows[key] = ttk.Label(row, text="$0.00", style="Card.TLabel")
            self.rows[key].grid(row=0, column=1, sticky="e")
        ttk.Separator(p).grid(row=11, column=0, sticky="ew", pady=12)
        self.alerta = ttk.Label(p, text="", style="Muted.TLabel", wraplength=400, justify="left")
        self.alerta.grid(row=12, column=0, sticky="ew")
        ttk.Button(p, text="Ver referencias oficiales", command=self._referencias).grid(row=13, column=0, sticky="w", pady=(7, 0))

    @staticmethod
    def _referencias() -> None:
        for url in (
            "https://sidof.segob.gob.mx/notas/docFuente/5777219",
            "https://www.gob.mx/conasami/es/articulos/se-publican-en-el-diario-oficial-de-la-federacion-los-salarios-minimos-vigentes-a-partir-del-1-de-enero-de-2026",
            "https://portalhcd.diputados.gob.mx/LeyesBiblio/PortalWeb/Leyes/Vigentes/PDF/125_230421.pdf",
        ):
            webbrowser.open_new_tab(url)

    @staticmethod
    def _number(value: str, name: str) -> float:
        try:
            amount = float(value.replace(",", ""))
        except ValueError as exc:
            raise ValueError(f"Revisa el campo «{name}»: escribe un número válido.") from exc
        if amount < 0:
            raise ValueError(f"El campo «{name}» no puede ser negativo.")
        return amount

    @staticmethod
    def _money(value: float) -> str:
        return f"${value:,.2f}"

    def calcular(self) -> None:
        try:
            tarifa = self._number(self.vars["tarifa"].get(), "Tarifa por hora")
            horas = self._number(self.vars["horas"].get(), "Horas ordinarias")
            extras = self._number(self.vars["extra"].get(), "Horas extra")
            otros = self._number(self.vars["otros"].get(), "Otros ingresos")
            imss = self._number(self.vars["imss"].get(), "IMSS")
            descuentos = self._number(self.vars["descuentos"].get(), "Descuentos")
            jornada = self._number(self.vars["jornada"].get(), "Horas de jornada diaria")
        except ValueError as exc:
            # While a user is typing, avoid repeated dialogs; show the message in the output area.
            if hasattr(self, "alerta"):
                self.alerta.configure(text=str(exc))
            return

        doble_h = min(extras, 9.0)
        triple_h = max(0.0, extras - 9.0)
        ordinario = tarifa * horas
        extra_doble = tarifa * 2 * doble_h
        extra_triple = tarifa * 3 * triple_h
        bruto = ordinario + extra_doble + extra_triple + otros
        isr = isr_por_periodo(bruto, self.vars["periodo"].get())
        neto = bruto - isr - imss - descuentos
        values = {"ordinario": ordinario, "extra_doble": extra_doble, "extra_triple": extra_triple,
                  "otros": otros, "bruto": bruto, "isr": isr, "imss": imss, "descuentos": descuentos}
        for key, amount in values.items():
            self.rows[key].configure(text=self._money(amount))
        self.neto.configure(text=self._money(neto))

        zone = self.vars["zona"].get()
        salario_minimo = MINIMOS[zone]
        jornada_horas = jornada
        alertas = [f"Referencia diaria 2026 ({zone}): {self._money(salario_minimo)}. Compara contra la jornada diaria real y el mínimo profesional aplicable."]
        if tarifa * jornada_horas < salario_minimo:
            alertas.insert(0, "Atención: la tarifa por hora podría quedar por debajo del mínimo diario 2026 para una jornada de 8 horas. Verifica jornada y salario mínimo profesional aplicable.")
        if extras > 9:
            alertas.append("Se exceden 9 horas extra en la semana: el excedente se estimó al triple conforme a la LFT.")
        if extras > 0:
            alertas.append("La LFT limita el tiempo extraordinario ordinario a 3 horas diarias y 3 veces por semana.")
        if neto < 0:
            alertas.append("Las deducciones capturadas superan las percepciones del periodo.")
        self.alerta.configure(text="\n\n".join(alertas))


if __name__ == "__main__":
    NominaApp().mainloop()
