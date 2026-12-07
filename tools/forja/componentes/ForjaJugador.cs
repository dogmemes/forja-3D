using UnityEngine;

// Forja: el personaje que controlas. Flechas o WASD para moverte, Espacio para saltar.
// Con Rigidbody usa la física (salta solo si está tocando el suelo); sin Rigidbody se mueve directo.
public class ForjaJugador : MonoBehaviour
{
    public float velocidad = 6f;
    public float fuerzaSalto = 7f;
    public bool modo2D = false;
    private Rigidbody rb;
    private Rigidbody2D rb2;
    private bool enSuelo = true;

    void Awake()
    {
        ForjaGlobals.Set("jugador", gameObject);
    }

    void Start()
    {
        rb = GetComponent<Rigidbody>();
        rb2 = GetComponent<Rigidbody2D>();
    }

    void Update()
    {
        float h = Input.GetAxis("Horizontal");
        float v = modo2D ? 0f : Input.GetAxis("Vertical");
        bool saltar = Input.GetKeyDown(KeyCode.Space);
        if (rb2 != null)
        {
            rb2.velocity = new Vector2(h * velocidad, rb2.velocity.y);
            if (saltar && enSuelo) { rb2.velocity = new Vector2(rb2.velocity.x, fuerzaSalto); enSuelo = false; }
        }
        else if (rb != null)
        {
            rb.velocity = new Vector3(h * velocidad, rb.velocity.y, v * velocidad);
            if (saltar && enSuelo) { rb.velocity = new Vector3(rb.velocity.x, fuerzaSalto, rb.velocity.z); enSuelo = false; }
        }
        else
        {
            if (modo2D) transform.Translate(h * velocidad * Time.deltaTime, 0, 0);
            else transform.Translate(h * velocidad * Time.deltaTime, 0, v * velocidad * Time.deltaTime);
        }
    }

    void OnCollisionEnter(Collision c) { enSuelo = true; }
    void OnCollisionEnter2D(Collision2D c) { enSuelo = true; }
}
