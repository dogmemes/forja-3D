using UnityEngine;
using UnityEngine.SceneManagement;

// Forja: vida del objeto. Los enemigos le quitan con RecibirDanio. Al llegar a 0:
// si es el jugador se reinicia la escena; si no, el objeto desaparece.
public class ForjaVida : MonoBehaviour
{
    public int vida = 3;
    public bool reiniciarAlMorir = true;

    void Start()
    {
        if (CompareTag("Player") || GetComponent<ForjaJugador>() != null) ForjaGlobals.Set("vida", vida);
    }

    public void RecibirDanio(int cuanto)
    {
        vida -= cuanto;
        Debug.Log(name + " recibió daño, vida: " + vida);
        if (GetComponent<ForjaJugador>() != null) ForjaGlobals.Set("vida", vida);
        if (vida <= 0)
        {
            if (reiniciarAlMorir && GetComponent<ForjaJugador>() != null) SceneManager.LoadScene(SceneManager.GetActiveScene().name);
            else Destroy(gameObject);
        }
    }

    public void Curar(int cuanto)
    {
        vida += cuanto;
        if (GetComponent<ForjaJugador>() != null) ForjaGlobals.Set("vida", vida);
    }
}
