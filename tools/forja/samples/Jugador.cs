using UnityEngine;
using System.Collections;
using System.Collections.Generic;

public class Jugador : MonoBehaviour
{
    [Header("Movimiento")]
    public float velocidad = 4f;
    public int vidas = 3;
    private Rigidbody2D rb;
    private List<string> inventario = new List<string>();
    private Dictionary<string, int> stats = new Dictionary<string, int>();
    public static int jugadores = 0;
    enum Estado { Quieto, Corriendo }
    Estado estado = Estado.Quieto;

    void Awake() { jugadores++; }

    void Start()
    {
        rb = GetComponent<Rigidbody2D>();
        inventario.Add("espada");
        inventario.Add("escudo");
        stats["fuerza"] = 2;
        stats.Add("magia", 5);
        Debug.Log($"Hola {name}, tengo {vidas} vidas, {inventario.Count} cosas y fuerza {stats["fuerza"]}");
        int suma = 0;
        for (int i = 0; i < 5; i++) { if (i % 2 == 0) continue; suma += i; }
        Debug.Log("suma impares: " + suma + " / " + 7 / 2 + " / " + 7f / 2 + " / " + (-7 % 3));
        foreach (var cosa in inventario) Debug.Log("tengo " + cosa.ToUpper());
        string texto = "  Hola Mundo  ";
        Debug.Log(texto.Trim() + "|" + texto.Length + "|" + texto.Contains("Mundo") + "|" + $"{3.14159:F2}");
        StartCoroutine(Parpadear(2));
        var mayores = new List<int> { 5, 1, 8, 3 };
        mayores.Sort();
        Debug.Log("ordenados: " + string.Join(",", mayores) + " max " + Mathf.Max(3, 9) + " clamp " + Mathf.Clamp(15, 0, 10));
        switch (vidas) { case 1: Debug.Log("una"); break; case 3: Debug.Log("tres"); break; default: Debug.Log("otra"); break; }
        try { int[] arr = new int[2]; arr[5] = 1; } catch (System.Exception e) { Debug.Log("Error capturado"); }
        Debug.Log("jugadores: " + jugadores + " estado " + estado);
    }

    IEnumerator Parpadear(int veces)
    {
        for (int i = 0; i < veces; i++)
        {
            yield return new WaitForSeconds(0.5f);
            Debug.Log("parpadeo " + (i + 1));
        }
    }

    void Update()
    {
        float h = Input.GetAxis("Horizontal");
        transform.Translate(h * velocidad * Time.deltaTime, 0, 0);
        if (Input.GetKeyDown(KeyCode.Space)) rb.velocity = new Vector2(rb.velocity.x, 7);
        if (Input.GetKeyDown(KeyCode.E)) { var b = Instantiate("Moneda", transform.position + Vector3.right * 2, Quaternion.identity); Debug.Log("creé " + b.name); }
    }

    void OnCollisionEnter2D(Collision2D col)
    {
        if (col.gameObject.CompareTag("enemigo")) { vidas--; Debug.Log("¡Auch! me quedan " + vidas); if (vidas <= 0) Destroy(gameObject); }
    }

    public int Doble(int x) => x * 2;
}
