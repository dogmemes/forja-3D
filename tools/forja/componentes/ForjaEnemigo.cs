using UnityEngine;

// Forja: enemigo. Si el jugador está cerca lo persigue; al tocarlo le quita vida (necesita ForjaVida en el jugador).
public class ForjaEnemigo : MonoBehaviour
{
    public float velocidad = 2f;
    public float distanciaVision = 8f;
    public int danio = 1;
    public float esperaEntreGolpes = 1f;
    private float ultimoGolpe = -10f;

    GameObject Jugador()
    {
        var j = ForjaGlobals.Get("jugador");
        if (j == null) j = GameObject.FindWithTag("Player");
        return j;
    }

    void Update()
    {
        GameObject j = Jugador();
        if (j == null) return;
        Vector3 hacia = j.transform.position - transform.position;
        if (hacia.magnitude < distanciaVision && hacia.magnitude > 0.1f)
        {
            transform.position = Vector3.MoveTowards(transform.position, j.transform.position, velocidad * Time.deltaTime);
        }
    }

    void Golpear(GameObject otro)
    {
        if (Time.time - ultimoGolpe < esperaEntreGolpes) return;
        ForjaVida vida = otro.GetComponent<ForjaVida>();
        if (vida != null && otro.GetComponent<ForjaJugador>() != null)
        {
            vida.RecibirDanio(danio);
            ultimoGolpe = Time.time;
        }
    }

    void OnCollisionEnter(Collision c) { Golpear(c.gameObject); }
    void OnCollisionEnter2D(Collision2D c) { Golpear(c.gameObject); }
    void OnTriggerEnter(Collider c) { Golpear(c.gameObject); }
    void OnTriggerEnter2D(Collider2D c) { Golpear(c.gameObject); }
}
