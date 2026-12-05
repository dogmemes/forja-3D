import java.util.ArrayList;
import java.util.HashMap;

public class Moneda extends MonoBehaviour {
    public int valor = 10;
    private float tiempo = 0f;
    private ArrayList<Integer> historial = new ArrayList<>();
    private HashMap<String, Integer> conteo = new HashMap<>();

    void Start() {
        System.out.println("Moneda de " + valor + " lista: " + true);
        historial.add(1); historial.add(2);
        conteo.put("oro", 3);
        for (int x : historial) System.out.println("x=" + x);
        System.out.println("oro " + conteo.get("oro") + " tamaño " + historial.size() + " " + Math.max(2, 5) + " " + String.valueOf(3.5));
        String s = "Hola";
        System.out.println(s.toUpperCase() + " " + s.length() + " " + s.charAt(1) + " " + s.equals("Hola"));
    }

    @Override
    void Update() {
        tiempo += Time.deltaTime;
        transform.Rotate(0, 0, 90 * Time.deltaTime);
        if (tiempo > 0.25f && tiempo - Time.deltaTime <= 0.25f) System.out.println("giré " + (int) (tiempo * 100) / 100.0);
    }

    void OnTriggerEnter2D(Collider2D otro) {
        if (otro.CompareTag("Player")) {
            System.out.println("¡Moneda!");
            Destroy(gameObject);
        }
    }
}
